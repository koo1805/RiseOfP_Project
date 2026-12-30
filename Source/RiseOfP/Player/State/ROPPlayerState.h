// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/PlayerState.h>
#include <AbilitySystemInterface.h>
#include <Data/Stat/ROPPlayerStat.h>
#include "ROPPlayerState.generated.h"

class UROPGrowthManagerComponent;
class UROPCurrencyManagerComponent;
class UROPAbilitySystemComponent;
class UROPInventoryManagerComponent;
struct FGameplayTag;
class UROPAbilitySet;
class UROPAttributeSetCommon;
class UROPAttributeSetPlayer;
class AROPPlayerController;
class AROPPlayerState;

/* 플레이어 생존 상태 (서버가 ASC의 State.Downed / State.Dead 태그로 정해 모든 클라이언트에 복제) */
UENUM(BlueprintType)
enum class EROPPlayerLifeState : uint8
{
    Alive,
    Downed,
    Dead,
};

DECLARE_MULTICAST_DELEGATE_ThreeParams(FROPOnPlayerLifeStateChanged, AROPPlayerState* /*PlayerState*/, EROPPlayerLifeState /*NewState*/, EROPPlayerLifeState /*OldState*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnPlayerNameChanged, AROPPlayerState* /*PlayerState*/);

/**
 *
 */
UCLASS()
class RISEOFP_API AROPPlayerState : public APlayerState
                                    , public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
    AROPPlayerState();

#pragma region[Interfaces]
private:
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
#pragma endregion

#pragma region[Parent Functions Override]
private:
    virtual void PostInitializeComponents() override;
    virtual void SetOwner(AActor* NewOwner) override;
    virtual void OnRep_Owner() override;
    virtual void Destroyed() override;
    virtual void CopyProperties(APlayerState* PlayerState) override;
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void SetPlayerName(const FString& S) override;
    virtual void OnRep_PlayerName() override;
#pragma endregion

#pragma region[Life State]
public:
    /* 생존 상태 (모든 머신, 클라이언트는 복제된 값). 파티원 HUD 표시·전원 기절 판정 등에 사용 */
    UFUNCTION(BlueprintPure, Category = "Player")
    EROPPlayerLifeState GetLifeState() const { return LifeState; }

    /* 생존 상태가 바뀜 (서버·모든 클라이언트) */
    FROPOnPlayerLifeStateChanged OnLifeStateChanged;

    /* 이름이 바뀜 (서버·모든 클라이언트) */
    FROPOnPlayerNameChanged OnPlayerNameChanged;

private:
    /* Server - ASC의 State.Downed / State.Dead 태그 변경을 구독 */
    void BindLifeStateTags();

    /* Server - 태그 변경 → 생존 상태 다시 계산 */
    void OnLifeStateTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* Server - 지금 태그로 생존 상태를 정한다 */
    void RefreshLifeState();

private:
    UFUNCTION()
    void OnRep_LifeState(EROPPlayerLifeState OldState);
#pragma endregion

#pragma region[Member Functions]
public:
    UROPInventoryManagerComponent* GetInventoryManagerComponent() const { return InventoryManagerComponent; }
    UROPCurrencyManagerComponent* GetCurrencyManagerComponent() const { return CurrencyManagerComponent; }
    UROPGrowthManagerComponent* GetGrowthManagerComponent() const { return GrowthManagerComponent; }

    /* Server - 저장소에서 이 플레이어를 가리키는 ID. 비어 있으면 저장하지 않는 플레이어 (UROPPlayerSaveComponent가 정한다) */
    const FString& GetSavePlayerId() const { return SavePlayerId; }
    void SetSavePlayerId(const FString& NewSavePlayerId) { SavePlayerId = NewSavePlayerId; }

    /* 이번 플레이가 저장되지 않는다고 본인에게 안내해야 하는지 (서버가 정해 본인에게만 복제) */
    bool ShouldNotifySaveDisabled() const { return bNotifySaveDisabled; }
    void SetNotifySaveDisabled(bool bNotify) { bNotifySaveDisabled = bNotify; }

private:
    /* 플레이어 Pawn Possessed 이벤트 처리 함수 */
    UFUNCTION()
    void OnHandlePawnSet(APlayerState* Player, APawn* NewPawn, APawn* OldPawn);

private:
    /* Local Client - Owner Player Controller의 AbilityInput Binding */
    void BindingAbilityInputToController();

    /* Local Client - Owner Player Controller의 AbilityInput Unbinding */
    void UnbindingAbilityInputToController();

    /*초기 Ability 및 GE 적용, Attribute 초기화 */
    void ApplyInitialAbilitySet();

    /* Server - 인벤토리의 슬롯 묶음별 활성 아이템 변경 이벤트 처리 함수 */
    void OnHandleActiveEquipmentItemChanged(const FGameplayTag& GroupTag, const FPrimaryAssetId& ItemId);

    /* Server - 해당 Pawn의 장비 액터 컴포넌트에 슬롯 묶음의 활성 아이템 적용. ItemId가 비어 있으면 제거 */
    void ApplyActiveEquipmentToPawn(APawn* TargetPawn, const FGameplayTag& GroupTag, const FPrimaryAssetId& ItemId);
#pragma endregion

private:
    /* Ability Input Binding 여부 */
    uint8 bBindingAbilityInput : 1;

    /* 초기 Ability 및 GameplayEffect 적용 여부 */
    uint8 bGrantedInitialAbilitySet : 1;

private:
    /* 저장소의 플레이어 ID (서버에만 있고 복제하지 않는다. 맵을 옮기면 CopyProperties로 넘긴다) */
    FString SavePlayerId;

    /* 저장되지 않는다는 안내가 필요함. 접속했을 때 한 번만 알리도록 맵을 옮길 때는 넘기지 않는다 */
    UPROPERTY(Replicated)
    bool bNotifySaveDisabled = false;

private:
    /* 생존 상태 (서버가 정해 복제) */
    UPROPERTY(ReplicatedUsing = OnRep_LifeState)
    EROPPlayerLifeState LifeState = EROPPlayerLifeState::Alive;

private:
    /* 플레이어 기본 스텟(이후 DB 백엔드 연동등에 따라 달라질 수 있음) */
    UPROPERTY(EditDefaultsOnly, Category = "AbilitySystem", meta = (AllowPrivateAccess))
    TObjectPtr<UROPPlayerStat> InitialStatValues;

    /* 기본 부여할 Ability 및 GameplayEffect Set */
    UPROPERTY(EditDefaultsOnly, Category = "AbilitySystem", meta = (AllowPrivateAccess))
    TObjectPtr<UROPAbilitySet> InitialAbilitySet;

    /* Ability System Component */
    UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
    TObjectPtr<UROPAbilitySystemComponent> AbilitySystemComponent;

    /* 공통 Attribute (체력, 공격력, 방어력) */
    UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
    TObjectPtr<UROPAttributeSetCommon> AttributeSetCommon;

    /* 플레이어 전용 Attribute (스태미나, 페이블) */
    UPROPERTY(VisibleAnywhere, Category = "AbilitySystem")
    TObjectPtr<UROPAttributeSetPlayer> AttributeSetPlayer;

    /* 인벤토리 (아이템 보유, 장비 슬롯, 활성 무기 슬롯). 캐릭터가 바뀌어도 유지되도록 PlayerState에 둔다 */
    UPROPERTY(VisibleAnywhere, Category = "Inventory")
    TObjectPtr<UROPInventoryManagerComponent> InventoryManagerComponent;
    
    /* 재화 (에르고). 캐릭터가 바뀌어도 유지되도록 PlayerState에 둔다 */
    UPROPERTY(VisibleAnywhere, Category = "Currency")
    TObjectPtr<UROPCurrencyManagerComponent> CurrencyManagerComponent;
    
    /* 강화 (레벨, 스탯). 캐릭터가 바뀌어도 유지되도록 PlayerState에 둔다 */
    UPROPERTY(VisibleAnywhere, Category = "Growth")
    TObjectPtr<UROPGrowthManagerComponent> GrowthManagerComponent;
};
