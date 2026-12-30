// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGA_Pickup.h"
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Item/Pickup/ROPItemPickup.h>

UROPGA_Pickup::UROPGA_Pickup()
{
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_ItemPickup;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_ItemPickup));
}

void UROPGA_Pickup::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    UAnimMontage* PickupMontage = FindActionMontage(PickupActionName);
    UAbilityTask_PlayMontageAndWait* MontageTask = PickupMontage
        ? UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, PickupMontage)
        : nullptr;

    if (!MontageTask)
    {
        /* 몽타주가 없으면 바로 끝낸다 (서버는 EndAbility에서 아이템을 준다) */
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        return;
    }

    MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnPickupMontageFinished);
    MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnPickupMontageFinished);
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnPickupMontageInterrupted);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnPickupMontageInterrupted);
    MontageTask->ReadyForActivation();
}

void UROPGA_Pickup::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    /* 대상 정보가 Super에서 지워지기 전에 준다 */
    if (IsEndAbilityValid(Handle, ActorInfo) && !bWasCancelled && HasAuthority(&ActivationInfo))
    {
        GivePickupItems();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_Pickup::OnPickupMontageFinished()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_Pickup::OnPickupMontageInterrupted()
{
    if (IsActive())
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}

void UROPGA_Pickup::GivePickupItems() const
{
    /* 그 사이 다른 플레이어가 주웠거나 멀어졌으면 주지 않는다 */
    if (!RevalidateTarget())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Pickup skipped : target no longer valid [%s]"), *GetNameSafe(GetInteractTarget()));
        return;
    }

    if (AROPItemPickup* Pickup = Cast<AROPItemPickup>(GetInteractTarget()))
    {
        Pickup->TryGiveItems(GetAvatarActorFromActorInfo());
    }
}