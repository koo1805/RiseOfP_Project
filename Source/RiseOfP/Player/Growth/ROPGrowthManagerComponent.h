// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <ActiveGameplayEffectHandle.h>
#include <GameplayTagContainer.h>
#include <Data/Growth/ROPGrowthData.h>
#include "ROPGrowthManagerComponent.generated.h"

/* 레벨과 스탯. 함께 바뀌므로 한 묶음으로 복제한다 */
USTRUCT()
struct FROPGrowthState
{
    GENERATED_BODY()

public:
    /* 통합 레벨. 0이면 아직 초기화·복제되지 않은 상태 */
    UPROPERTY()
    int32 Level = 0;

    UPROPERTY()
    TArray<FROPGrowthStatEntry> Stats;
};

/* 레벨이나 스탯이 바뀌었을 때 (서버와 소유 클라이언트에서 발생) */
DECLARE_MULTICAST_DELEGATE(FROPOnGrowthChanged);

/* 강화 요청의 처리 결과 (요청한 클라이언트에서 발생) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnUpgradeResult, bool /* bAccepted */);

/**
 * 플레이어 강화 컴포넌트 (PlayerState에 붙인다)
 *  - 레벨과 스탯은 서버에서만 바뀌고, 소유 클라이언트에게만 복제된다.
 *  - 능력치 보너스는 Infinite GE 하나로 적용하고, 강화할 때 그 GE의 SetByCaller 값만 바꾼다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPGrowthManagerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPGrowthManagerComponent();

#pragma region[Parent Functions Override]
public:
    virtual void InitializeComponent() override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
#pragma endregion

#pragma region[Upgrade]
public:
    /* 강화 요청. Increases는 스탯별로 올릴 양, ExpectedLevel은 요청할 때 화면에 보이던 레벨.
       하나라도 맞지 않으면 아무것도 바꾸지 않는다 */
    UFUNCTION(Server, Reliable)
    void ServerRequestUpgrade(const TArray<FROPGrowthStatEntry>& Increases, int32 ExpectedLevel);

private:
    /* Server - 검증, 비용 차감, 적용. 거절하면 false */
    bool TryUpgrade(const TArray<FROPGrowthStatEntry>& Increases, int32 ExpectedLevel);

    /* 요청마다 한 번. 레벨·스탯 복제보다 먼저 도착할 수 있으므로 값은 OnGrowthChanged에서 읽는다 */
    UFUNCTION(Client, Reliable)
    void ClientNotifyUpgradeResult(bool bAccepted);
#pragma endregion

#pragma region[Server Functions]
public:
    /* 현재 스탯으로 강화 GE를 적용하거나 갱신한다. 최대치가 늘면 늘어난 만큼 현재치도 올린다 */
    void RefreshGrowthEffect();

    /* 맵 이동 시 이전 PlayerState의 레벨과 스탯을 그대로 가져온다 */
    void CopyFrom(const UROPGrowthManagerComponent* Other);

    /* 저장된 강화 횟수로 레벨과 스탯을 되돌린다. Upgrades에 없는 스탯은 시작 값 */
    void RestoreUpgrades(const TArray<FROPGrowthStatEntry>& Upgrades);
#pragma endregion

#pragma region[Query Functions]
public:
    UFUNCTION(BlueprintPure, Category = "Growth")
    int32 GetLevel() const { return GrowthState.Level; }

    UFUNCTION(BlueprintPure, Category = "Growth")
    int32 GetStat(FGameplayTag StatTag) const;

    UFUNCTION(BlueprintPure, Category = "Growth")
    int32 GetInitialStat(FGameplayTag StatTag) const;

    /* FromLevel에서 LevelCount만큼 올리는 총비용. 계산할 수 없으면 -1 */
    UFUNCTION(BlueprintPure, Category = "Growth")
    int64 GetUpgradeCost(int32 FromLevel, int32 LevelCount) const;

    UFUNCTION(BlueprintPure, Category = "Growth")
    const UROPGrowthData* GetGrowthData() const { return GrowthData; }

    const TArray<FROPGrowthStatEntry>& GetStats() const { return GrowthState.Stats; }
#pragma endregion

public:
    FROPOnGrowthChanged OnGrowthChanged;
    FROPOnUpgradeResult OnUpgradeResult;

private:
    bool HasServerAuthority() const;

    void NotifyGrowthChanged();

    UFUNCTION()
    void OnRep_GrowthState();

private:
    /* 강화 설정 (BP_PlayerState의 이 컴포넌트에서 지정) */
    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    TObjectPtr<UROPGrowthData> GrowthData;

    UPROPERTY(ReplicatedUsing = OnRep_GrowthState)
    FROPGrowthState GrowthState;

    /* Server - 적용 중인 강화 GE */
    FActiveGameplayEffectHandle GrowthEffectHandle;
};