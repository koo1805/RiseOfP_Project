// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayTagContainer.h>
#include "ROPCurrencyManagerComponent.generated.h"

/* 재화 한 종류의 보유량 */
USTRUCT()
struct FROPCurrencyEntry
{
    GENERATED_BODY()

public:
    /* 재화 종류 (Currency 하위 태그) */
    UPROPERTY()
    FGameplayTag CurrencyTag;

    UPROPERTY()
    int32 Amount = 0;
};

/* 보유량이 바뀌었을 때 (서버와 소유 클라이언트에서 발생) */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FROPOnCurrencyChanged, const FGameplayTag& /* CurrencyTag */, int32 /* NewAmount */, int32 /* OldAmount */);

/**
 * 재화 관리 컴포넌트 (PlayerState에 붙인다)
 *  - 값은 서버에서만 바뀌고, 소유 클라이언트에게만 복제된다.
 *  - 클라이언트가 직접 증감을 요청하는 RPC는 두지 않는다. 상점·레벨업 등은 각자의 서버 로직에서 TrySpendCurrency를 부른다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPCurrencyManagerComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPCurrencyManagerComponent();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
#pragma endregion

#pragma region[Server Functions]
public:
    /* 재화 추가. 실제로 추가된 양 반환 (int32 최댓값에서 멈춘다) */
    int32 AddCurrency(const FGameplayTag& CurrencyTag, int32 Amount);

    /* 재화 사용. 부족하면 아무것도 바꾸지 않고 false */
    bool TrySpendCurrency(const FGameplayTag& CurrencyTag, int32 Amount);

    /* 맵 이동 시 이전 PlayerState의 재화를 그대로 가져온다 */
    void CopyFrom(const UROPCurrencyManagerComponent* Other);

    /* 저장해 둔 보유량으로 바꾼다 (저장소에서 불러온 플레이어 데이터). 획득 / 사용에는 쓰지 않는다 */
    void RestoreCurrency(const FGameplayTag& CurrencyTag, int32 Amount);
#pragma endregion

#pragma region[Query Functions]
public:
    UFUNCTION(BlueprintPure, Category = "Currency")
    int32 GetCurrency(FGameplayTag CurrencyTag) const;
#pragma endregion

public:
    FROPOnCurrencyChanged OnCurrencyChanged;

private:
    bool HasServerAuthority() const;

    /* Server - 값 변경 + 알림 */
    void SetCurrency(const FGameplayTag& CurrencyTag, int32 NewAmount);

    void NotifyCurrencyChanged(const FGameplayTag& CurrencyTag, int32 NewAmount, int32 OldAmount);

    static int32 FindAmount(const TArray<FROPCurrencyEntry>& Entries, const FGameplayTag& CurrencyTag);

    UFUNCTION()
    void OnRep_Currencies(const TArray<FROPCurrencyEntry>& OldCurrencies);

private:
    /* 재화 목록. 종류가 몇 개뿐이라 일반 배열로 복제한다. 한 번 생긴 항목은 0이 되어도 지우지 않는다 */
    UPROPERTY(ReplicatedUsing = OnRep_Currencies)
    TArray<FROPCurrencyEntry> Currencies;
};