// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_SwitchWeapon.generated.h"

class UROPInventoryManagerComponent;
class UAnimMontage;

/**
 * 무기 전환 Ability
 *
 * 무기 슬롯 묶음에서 아이템이 장착된 다음 슬롯을 활성 슬롯으로 바꾸고, 새 무기의 전환 몽타주를 재생한다.
 *  1. 조작 중인 클라이언트와 서버가 같은 방식으로 다음 슬롯과 전환 몽타주를 구한다 (인벤토리는 소유자에게 복제됨).
 *  2. 서버 : 활성 슬롯 변경 → 무기 액터와 ActionGroup이 새 무기 것으로 바뀐다 (각 머신에 복제).
 *  3. 전환 몽타주 재생. 몽타주의 WeaponHide 노티파이 구간 동안 무기가 숨겨졌다가 구간 끝에 새 무기가 보인다.
 *  4. 몽타주가 끝나거나 끊기면 Ability 종료.
 *
 * 전환할 슬롯이 없으면(장착된 무기가 하나뿐이면) 활성화되지 않는다.
 * 전환 몽타주는 새 무기의 ActionGroup에서 SwitchMontageName으로 찾는다. 없으면 몽타주 없이 바로 바뀐다.
 */
UCLASS()
class RISEOFP_API UROPGA_SwitchWeapon : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_SwitchWeapon();

public:
    virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* 해당 슬롯에 장착된 무기의 ActionGroup에서 전환 몽타주를 찾는다. 없으면 nullptr */
    UAnimMontage* FindSwitchWeaponMontage(const UROPInventoryManagerComponent* InventoryManagerComponent, const FGameplayTag& SlotTag) const;

private:
    /* 전환 몽타주 종료 콜백 */
    UFUNCTION()
    void OnSwitchMontageFinished();

    UFUNCTION()
    void OnSwitchMontageCancelled();

private:
    /* 전환할 슬롯 묶음 (기본 = 무기) */
    UPROPERTY(EditDefaultsOnly, Category = "SwitchWeapon", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag SlotGroupTag;

    /* 새 무기의 ActionGroup에서 전환 몽타주를 찾을 때 쓰는 동작 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "SwitchWeapon")
    FName SwitchMontageName = TEXT("EquipWeapon");

    /* 전환 몽타주 재생 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "SwitchWeapon", meta = (ClampMin = "0.1"))
    float SwitchMontagePlayRate = 1.f;
};
