// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGA_MonsterOpening.h"
#include <Animation/AnimMontage.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

FGameplayEventData UROPGA_MonsterOpening::MakeOpeningEventData(UAnimMontage* Montage, AActor* Target)
{
    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_Ability_MonsterOpening;
    EventData.Target = Target;
    EventData.OptionalObject = Montage;

    return EventData;
}

UROPGA_MonsterOpening::UROPGA_MonsterOpening()
{
    /* 서버의 AI가 판단하고 서버에서만 실행한다 (몽타주는 ASC가 클라이언트로 복제) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* 발동 : Event.Ability.MonsterOpening 이벤트 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Ability_MonsterOpening;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_MonsterOpening));

    /* 등장 중 상태. 사망 Ability가 Ability.Action을 취소하므로 죽으면 같이 끝난다 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Opening);

    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
}

void UROPGA_MonsterOpening::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    OpeningMontage = TriggerEventData ? const_cast<UAnimMontage*>(Cast<UAnimMontage>(TriggerEventData->OptionalObject.Get())) : nullptr;
    if (!OpeningMontage)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Monster opening : no montage in event data"), *GetNameSafe(GetAvatarActorFromActorInfo()));
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 깨우는 이벤트를 먼저 기다린다 (몽타주 시작과 같은 프레임에 온 이벤트도 받도록) */
    WakeEventTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_AI_Opening_Wake, nullptr, true);
    WakeEventTask->EventReceived.AddDynamic(this, &UROPGA_MonsterOpening::OnWakeEventReceived);
    WakeEventTask->ReadyForActivation();

    MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, OpeningMontage);
    MontageTask->OnCompleted.AddDynamic(this, &UROPGA_MonsterOpening::OnMontageFinished);
    MontageTask->OnBlendOut.AddDynamic(this, &UROPGA_MonsterOpening::OnMontageFinished);
    MontageTask->OnInterrupted.AddDynamic(this, &UROPGA_MonsterOpening::OnMontageCancelled);
    MontageTask->OnCancelled.AddDynamic(this, &UROPGA_MonsterOpening::OnMontageCancelled);
    MontageTask->ReadyForActivation();

    if (!IsActive())
    {
        /* 몽타주 재생 실패 → 태스크가 취소 콜백으로 이미 끝냈다 */
        return;
    }

    /* 발동할 때 이미 대상이 있었으면 대기 없이 바로 일어난다 */
    if (TriggerEventData && TriggerEventData->Target)
    {
        Wake();
    }
}

void UROPGA_MonsterOpening::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* InstancedPerActor라 다음 발동에 남지 않게 비운다 */
        OpeningMontage = nullptr;
        MontageTask = nullptr;
        WakeEventTask = nullptr;
        bWoken = false;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_MonsterOpening::Wake()
{
    if (bWoken || !IsActive() || !OpeningMontage)
    {
        return;
    }

    bWoken = true;

    if (WakeEventTask)
    {
        WakeEventTask->EndTask();
        WakeEventTask = nullptr;
    }

    if (OpeningMontage->GetSectionIndex(WakeSectionName) == INDEX_NONE)
    {
        /* 일어나는 섹션이 없으면 대기 루프가 끝나지 않으므로 몽타주를 멈추고 끝낸다 */
        UE_LOG(LogROPAbility, Warning, TEXT("[%s] Monster opening : montage %s has no section [%s]"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(OpeningMontage), *WakeSectionName.ToString());
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        return;
    }

    /* 섹션 점프는 ASC가 클라이언트로 복제한다 */
    MontageJumpToSection(WakeSectionName);
}

void UROPGA_MonsterOpening::OnWakeEventReceived(FGameplayEventData Payload)
{
    Wake();
}

void UROPGA_MonsterOpening::OnMontageFinished()
{
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UROPGA_MonsterOpening::OnMontageCancelled()
{
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
