// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_SwitchWeapon.h"
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Animation/AnimMontage.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_SwitchWeapon::UROPGA_SwitchWeapon()
{
    /* Ability 활성화 입력 트리거 지정 */
    SetActivateInputTrigger(ETriggerEvent::Triggered);

    /* 어빌리티 식별 태그 */
    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_SwitchWeapon));

    /* 어빌리티 실행 동안 지정되는 상태 태그 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Action_WeaponSwitch);

    /* Owner가 특정 상태일 때 어빌리티 실행이 되지 않도록 막음 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Action);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Peace);
   
    /* 조작 중인 클라이언트에서 바로 몽타주를 재생하고 서버가 확정한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    SlotGroupTag = ROPGameplayTags::Item_EquipmentSlots_Weapons;
}

bool UROPGA_SwitchWeapon::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
    {
        return false;
    }

    /* 전환할 다음 슬롯이 있어야 한다 */
    const UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get());
    return InventoryManagerComponent && InventoryManagerComponent->FindNextSlot(SlotGroupTag).IsValid();
}

void UROPGA_SwitchWeapon::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    UROPInventoryManagerComponent* InventoryManagerComponent = UROPGameplayFunctionLibrary::GetInventoryManagerComponent(ActorInfo->OwnerActor.Get());
    const FGameplayTag NextSlotTag = InventoryManagerComponent ? InventoryManagerComponent->FindNextSlot(SlotGroupTag) : FGameplayTag();
    if (!NextSlotTag.IsValid())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 슬롯을 바꾸기 전에 새 무기의 전환 몽타주를 구한다 (클라이언트와 서버가 같은 결과를 얻는다) */
    UAnimMontage* SwitchMontage = FindSwitchWeaponMontage(InventoryManagerComponent, NextSlotTag);

    /* 서버 : 활성 슬롯 변경. 무기 액터와 ActionGroup이 새 무기 것으로 바뀐다 */
    if (HasAuthority(&ActivationInfo))
    {
        /*
         * 전환 몽타주가 있으면 새 무기가 숨겨진 상태로 복제되게 한다.
         * (다른 클라이언트에 무기 액터가 몽타주보다 먼저 도착해 잠깐 보이는 것을 막는다)
         * 서버에서 몽타주의 WeaponHide 구간이 끝나면 해제되고, 구간이 없거나 끊긴 경우는 EndAbility에서 해제한다.
         */
        if (SwitchMontage)
        {
            if (UROPEquipmentActorComponent* EquipmentActorComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(ActorInfo->AvatarActor.Get()))
            {
                EquipmentActorComponent->SetPendingReveal(SlotGroupTag, true);
            }
        }

        if (!InventoryManagerComponent->SetActiveSlot(NextSlotTag))
        {
            EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
            return;
        }
    }

    /*
     * 조작 중인 클라이언트(예측) : 곧 바뀔 무기를 미리 알려 둔다.
     * 서버의 교체가 도착하기 전에 몽타주의 WeaponHide 구간이 끝나도 이전 무기가 다시 보이지 않는다.
     */
    else if (IsLocallyControlled() && SwitchMontage)
    {
        const FROPInventoryEntry* NextEntry = InventoryManagerComponent->GetEquippedEntry(NextSlotTag);
        UROPEquipmentActorComponent* EquipmentActorComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(ActorInfo->AvatarActor.Get());
        if (NextEntry && EquipmentActorComponent)
        {
            EquipmentActorComponent->SetPredictedItem(SlotGroupTag, NextEntry->ItemId);
        }
    }

    /* 전환 몽타주가 없으면 바로 종료 */
    if (!SwitchMontage)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
        return;
    }

    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
        this, NAME_None, SwitchMontage, SwitchMontagePlayRate);
    if (!MontageTask)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnSwitchMontageFinished);
    MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnSwitchMontageFinished);
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnSwitchMontageCancelled);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnSwitchMontageCancelled);
    MontageTask->ReadyForActivation();
}

void UROPGA_SwitchWeapon::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 서버 : 숨김 구간이 불리지 않았거나 끝나기 전에 끊긴 경우에도 새 무기가 보이게 한다 */
        UROPEquipmentActorComponent* EquipmentActorComponent = ActorInfo ? UROPGameplayFunctionLibrary::GetEquipmentActorComponent(ActorInfo->AvatarActor.Get()) : nullptr;
        if (EquipmentActorComponent)
        {
            if (HasAuthority(&ActivationInfo))
            {
                EquipmentActorComponent->SetPendingReveal(SlotGroupTag, false);
            }
            else
            {
                /* 조작 중인 클라이언트 : 예측이 거부되었거나 끝날 때까지 교체가 오지 않았으면 이전 무기를 다시 보인다 */
                EquipmentActorComponent->ClearPredictedItem(SlotGroupTag);
            }
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UAnimMontage* UROPGA_SwitchWeapon::FindSwitchWeaponMontage(const UROPInventoryManagerComponent* InventoryManagerComponent, const FGameplayTag& SlotTag) const
{
    const FROPInventoryEntry* Entry = InventoryManagerComponent ? InventoryManagerComponent->GetEquippedEntry(SlotTag) : nullptr;
    if (!Entry)
    {
        return nullptr;
    }

    /* 보유한 아이템의 ItemData는 서버 / 소유 클라이언트 모두 이미 로드돼 있다 */
    const UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(InventoryManagerComponent);
    const UROPItemData* ItemData = ItemSubsystem ? ItemSubsystem->GetItemData(Entry->ItemId) : nullptr;
    const FROPItemProperty_Weapon* WeaponProperty = ItemData ? ItemData->GetItemProperty<FROPItemProperty_Weapon>() : nullptr;
    if (!WeaponProperty || !WeaponProperty->ActionGroup)
    {
        return nullptr;
    }

    return WeaponProperty->ActionGroup->FindActionMontage(SwitchMontageName);
}

void UROPGA_SwitchWeapon::OnSwitchMontageFinished()
{
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_SwitchWeapon::OnSwitchMontageCancelled()
{
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
