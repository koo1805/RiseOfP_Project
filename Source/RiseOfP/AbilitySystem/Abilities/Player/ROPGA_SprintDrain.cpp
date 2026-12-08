// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_SprintDrain.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>

UROPGA_SprintDrain::UROPGA_SprintDrain()
{
    /* 질주 이동 판정과 Stamina 소모는 서버에서만 한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* 이동 컴포넌트가 질주 이동 시작 시 보내는 이벤트로 활성화 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Movement_SprintStart;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

void UROPGA_SprintDrain::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC || !HasAuthority(&ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 활성화 시점에 이미 질주 이동이 끝났다면(종료 이벤트를 놓친 경우 대비) 바로 종료 */
    if (!IsAvatarActuallySprinting())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
        return;
    }

    /* Stamina 소모 Effect 적용 */
    if (SprintDrainEffectClass)
    {
        const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(SprintDrainEffectClass, GetAbilityLevel());
        if (SpecHandle.IsValid())
        {
            SprintDrainEffectHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
        }
    }

    /* 질주 이동 종료 이벤트 대기 */
    UAbilityTask_WaitGameplayEvent* WaitSprintEndTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
        this,
        ROPGameplayTags::Event_Character_Movement_SprintEnd,
        nullptr,
        true,
        true);

    if (WaitSprintEndTask)
    {
        WaitSprintEndTask->EventReceived.AddDynamic(this, &UROPGA_SprintDrain::OnSprintEndEvent);
        WaitSprintEndTask->ReadyForActivation();
    }
}

void UROPGA_SprintDrain::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 정상 종료, 취소 모두 소모 Effect를 제거한다 */
        RemoveSprintDrainEffect();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_SprintDrain::OnSprintEndEvent(FGameplayEventData Payload)
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

bool UROPGA_SprintDrain::IsAvatarActuallySprinting() const
{
    AActor* AvatarActor = GetAvatarActorFromActorInfo();
    const UROPCharacterMovementComponent* CharacterMovementComponent =
        IsValid(AvatarActor) ? UROPGameplayFunctionLibrary::GetCharacterMovementComponent(AvatarActor) : nullptr;

    return CharacterMovementComponent &&
        EnumHasAnyFlags(CharacterMovementComponent->GetActiveMovementStateFlags(), EROPMovementStateFlags::Sprint);
}

void UROPGA_SprintDrain::RemoveSprintDrainEffect()
{
    if (!SprintDrainEffectHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RemoveActiveGameplayEffect(SprintDrainEffectHandle);
    }

    SprintDrainEffectHandle.Invalidate();
}
