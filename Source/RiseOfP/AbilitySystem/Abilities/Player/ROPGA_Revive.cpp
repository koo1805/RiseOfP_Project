// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Revive.h"
#include <AbilitySystemBlueprintLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/Coop/ROPCoopRules.h>

UROPGA_Revive::UROPGA_Revive()
{
    /* 기절한 동료가 돌려주는 소생 상호작용 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_Revive;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_Revive));
}

void UROPGA_Revive::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    bReviveSent = false;

    /* 서버 : 일으키는 동안 대상의 셀프 소생과 다른 동료의 소생을 막는다 (동료 소생 우선) */
    if (HasAuthority(&CurrentActivationInfo))
    {
        MarkTargetBeingRevived(Target);
    }

    UAnimMontage* ReviveMontage = FindActionMontage(ReviveActionName);
    UAbilityTask_PlayMontageAndWait* MontageTask = ReviveMontage
        ? UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, ReviveMontage)
        : nullptr;

    if (!MontageTask)
    {
        /* 몽타주가 없으면 바로 끝낸다 (서버는 EndAbility에서 소생 이벤트를 보낸다) */
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        return;
    }

    MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnReviveMontageFinished);
    MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnReviveMontageFinished);
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnReviveMontageInterrupted);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnReviveMontageInterrupted);
    MontageTask->ReadyForActivation();
}

void UROPGA_Revive::OnReviveMontageFinished()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_Revive::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 다시 검사(대상이 돌려주는 상호작용 태그)가 이 태그를 보고 거절하지 않게 먼저 뗀다 (끊겨도 뗀다) */
        ClearTargetBeingRevived();

        /* 대상 정보가 Super에서 지워지기 전에 보낸다 */
        if (!bWasCancelled)
        {
            SendReviveEvent();
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UROPGA_Revive::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
    if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
    {
        return false;
    }

    const AActor* Avatar = ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr;
    const AROPGSInGame* InGameState = UROPGameplayFunctionLibrary::GetROPGameState<AROPGSInGame>(Avatar);
    return InGameState && InGameState->IsRevivePhase() && InGameState->CanAffordRevive(InGameState->GetCoopRules()->AllyReviveCost);
}

void UROPGA_Revive::OnReviveMontageInterrupted()
{
    if (IsActive())
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}

void UROPGA_Revive::SendReviveEvent()
{
    if (bReviveSent || !HasAuthority(&CurrentActivationInfo))
    {
        return;
    }
    bReviveSent = true;

    /* 그 사이 대상이 일어났거나(다른 사람이 먼저 살림) 죽었거나 멀어졌으면 소생하지 않는다 */
    if (!RevalidateTarget())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Revive skipped : target no longer valid [%s]"), *GetNameSafe(GetInteractTarget()));
        return;
    }

    /* 그 사이 다른 소생으로 게이지가 모자라졌으면 소생하지 않는다 */
    AROPGSInGame* InGameState = UROPGameplayFunctionLibrary::GetROPGameState<AROPGSInGame>(this);
    if (!InGameState || !InGameState->IsRevivePhase() || !InGameState->TryConsumeReviveGauge(InGameState->GetCoopRules()->AllyReviveCost))
    {
        UE_LOG(LogROPAbility, Log, TEXT("Revive skipped : not revive phase or not enough revive gauge [%s]"), *GetNameSafe(GetInteractTarget()));
        return;
    }

    FGameplayEventData ReviveEventData;
    ReviveEventData.EventTag = ROPGameplayTags::Event_Character_Revive;
    ReviveEventData.Instigator = GetAvatarActorFromActorInfo();
    ReviveEventData.Target = GetInteractTarget();
    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetInteractTarget(), ROPGameplayTags::Event_Character_Revive, ReviveEventData);
}

void UROPGA_Revive::MarkTargetBeingRevived(AActor* Target)
{
    ClearTargetBeingRevived();

    UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (!TargetASC)
    {
        return;
    }

    /* 태그만 모두에게 복제 (본인 화면의 셀프 소생 안내, 다른 동료의 상호작용 대상 판정) */
    TargetASC->AddLooseGameplayTag(ROPGameplayTags::State_Downed_BeingRevived, 1, EGameplayTagReplicationState::TagOnly);
    BeingRevivedTargetASC = TargetASC;
}

void UROPGA_Revive::ClearTargetBeingRevived()
{
    if (UAbilitySystemComponent* TargetASC = BeingRevivedTargetASC.Get())
    {
        TargetASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Downed_BeingRevived, 1, EGameplayTagReplicationState::TagOnly);
    }

    BeingRevivedTargetASC.Reset();
}
