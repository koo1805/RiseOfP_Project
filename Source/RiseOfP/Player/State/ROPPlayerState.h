// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/PlayerState.h>
#include <AbilitySystemInterface.h>
#include <Data/Stat/ROPPlayerStat.h>
#include "ROPPlayerState.generated.h"

class UROPAbilitySystemComponent;
class UROPInventoryManagerComponent;
struct FGameplayTag;
class UROPAbilitySet;
class UROPAttributeSetCommon;
class UROPAttributeSetPlayer;
class AROPPlayerController;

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
#pragma endregion

#pragma region[Member Functions]
public:
    UROPInventoryManagerComponent* GetInventoryManagerComponent() const { return InventoryManagerComponent; }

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
};
