// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/Abilities/ROPGameplayAbility.h"
#include "Item/Data/Property/ROPItemProperty.h"
#include "ROPGA_QuickSlotUse.generated.h"

struct FROPItemProperty_SlotItem;
class UAnimMontage;
class UROPInventoryManagerComponent;
/**
* QuickSlot Use Input Ability
 *
 *  1. 선택된 퀵슬롯 묶음과 그 묶음의 활성 항목을 InventoryManager에 묻는다.
 *     (GetActiveEntry(GetSelectedQuickSlotGroup()). 묶음 안 슬롯 전환 응답을 기다리는 중이면 발동하지 않는다)
 *  2. 발동 시점에 항목을 확정한다 (UsingEntryId). 사용 중에 묶음 / 슬롯을 바꿔도 이번 사용은 그 항목으로 끝난다.
 *  3. 항목의 SlotItem 속성에서 UseMode와 사용 몽타주를 찾는다.
 *     - Instant : 몽타주의 Event.Ability.QuickSlot.UseItem 노티파이 시점에 서버가 UseItem (OnUse 순간 효과 + 1개 소모)
 *                 몽타주가 없으면 발동 즉시 UseItem
 *     - Hold    : 발동 시 서버가 BeginUseItem (OnUse 지속 효과), 입력을 떼면 종료 → 서버가 EndUseItem
 *  4. 효과 적용 / 소모는 서버에서만 한다. 결과(수량, 슬롯)는 인벤토리 복제로 클라이언트에 전달된다.
 */
UCLASS()
class RISEOFP_API UROPGA_QuickSlotUse : public UROPGameplayAbility
{
    GENERATED_BODY()
    
public:
    UROPGA_QuickSlotUse();
    
public:
    virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
    
    virtual void OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger) override;
private:
    /* 즉시 사용 : 몽타주 재생 후 노티파이 대기 / Hold 사용 : 효과 시작 */
    void StartInstantUse(const FROPItemProperty_SlotItem& SlotItemProperty);
    void StartHoldUse(const FROPItemProperty_SlotItem& SlotItemProperty);
    
    /* 사용 몽타주 재생. 몽타주가 없으면 false */
    bool PlayUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty, bool bEndOnMontageFinished);
    
    UAnimMontage* FindUseItemMontage(const FROPItemProperty_SlotItem& SlotItemProperty, const FName& ActionName);
    
private:
    UFUNCTION()
    void OnUseItemEvent(FGameplayEventData Payload);
    
    UFUNCTION()
    void OnUseItemMontageFinished();
    
    UFUNCTION()
    void OnUseItemMontageCancelled();
    
private:
    /* 이번 발동에서 사용하는 항목. 발동 시점에 확정한다 (포인터는 목록이 바뀌면 무효가 되므로 ID만 보관) */
    FGuid UsingEntryId;

    /* 이번 발동의 사용 방식 */
    EROPItemUseMode UsingMode = EROPItemUseMode::Instant;

    /* 서버 : Hold 사용 효과를 시작했는지 (EndAbility에서 EndUseItem을 부를지) */
    bool bUseApplied = false;
    
    /* 아이템 사용 시 움직일 수 없는 상태가 추가되었는지 저장하는 플래그 */
    bool bAddedImmobileTag = false;

    /* 사용 몽타주 이름 (SlotItem 속성의 ActionGroup에서 찾는다) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    FName UseItemMontageName = TEXT("UseItem");

    /* Hold 사용 몽타주 이름 (루프 구간이 있는 몽타주) */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    FName HoldUseItemMontageName = TEXT("HoldUseItem");

    /* 아이템 사용 몽타주 재생 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem", meta = (ClampMin = "0.1"))
    float UseItemMontagePlayRate = 1.0f;

    /* Hold 사용을 정상 종료(입력 뗌)했을 때 1개 소모할지 */
    UPROPERTY(EditDefaultsOnly, Category = "UseItem")
    bool bConsumeOnHoldEnd = true;
};
