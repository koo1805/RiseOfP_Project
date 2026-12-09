// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Character.h>
#include <AbilitySystemInterface.h>
#include "ROPCharacterBase.generated.h"

class UROPAttributeSetCommon;
class UMotionWarpingComponent;
class UROPEquipmentActorComponent;
class UROPActionGroupComponent;
class UROPItemData;
struct FGameplayTag;

UCLASS(Abstract)
class RISEOFP_API AROPCharacterBase : public ACharacter
                                    , public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AROPCharacterBase(const FObjectInitializer& ObjectInitializer);

#pragma region[Interfaces]
protected:
    virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
#pragma endregion

#pragma region[Parent Functions Override]
protected:
    virtual void PostInitializeComponents() override;
#pragma endregion

#pragma region[Member Functions]
public:
    /* 모션 워핑 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|MotionWarping")
    UMotionWarpingComponent* GetMotionWarpingComponent() const;

    UFUNCTION(BlueprintPure, Category = "Character|Component|EquipmentActor")
    UROPEquipmentActorComponent* GetEquipmentActorComponent() const;

    /* 액션 그룹(애님 레이어, 몽타주) 관리 컴포넌트 반환 */
    UFUNCTION(BlueprintPure, Category = "Character|Component|ActionGroup")
    UROPActionGroupComponent* GetActionGroupComponent() const;

    /* 현재 체력 / 최대 체력. 공통 AttributeSet이 없으면 0 */
    UFUNCTION(BlueprintPure, Category = "AbilitySystem|Attributes")
    float GetHealth() const;

    UFUNCTION(BlueprintPure, Category = "AbilitySystem|Attributes")
    float GetMaxHealth() const;

    /* 기절(State.Downed) 또는 사망(State.Dead) 상태인지. AbilitySystemComponent가 없으면(NPC, PlayerState 연결 전) false */
    UFUNCTION(BlueprintPure, Category = "AbilitySystem|State")
    bool IsDownedOrDead() const;

public:
    /*
     * 공통 AttributeSet. AttributeSet은 AbilitySystemComponent의 소유 액터에 있으므로
     * (플레이어 = PlayerState, 몬스터 = 자기 자신) AbilitySystemComponent를 거쳐 찾는다.
     * AbilitySystemComponent가 없으면(NPC, PlayerState 연결 전) nullptr.
     */
    const UROPAttributeSetCommon* GetCommonAttributeSet() const;

protected:
    /*
     * 장비 액터 변경 이벤트 처리 함수 (서버와 모든 클라이언트에서 불린다)
     * 무기 묶음이면 그 무기의 ActionGroup을 적용하고, 무기가 없어지면 기본 그룹으로 되돌린다.
     */
    virtual void OnHandleEquipmentActorChanged(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId, const UROPItemData* ItemData);
#pragma endregion

private:
    /* 모션워핑 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UMotionWarpingComponent> MotionWarpingComponent;

    /* 장비 액터 관리 컴포넌트 반환 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPEquipmentActorComponent> EquipmentActorComponent;

    /* 액션 그룹(애님 레이어, 몽타주) 관리 컴포넌트 */
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPActionGroupComponent> ActionGroupComponent;
};
