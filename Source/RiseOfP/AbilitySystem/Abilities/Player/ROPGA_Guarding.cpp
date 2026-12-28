// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Guarding.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPDefenseWindowComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPGA_Guarding::UROPGA_Guarding()
{
    /* 실제 가드 상태 판정과 태그 부여는 서버에서만 한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* 이동 컴포넌트가 가드 상태 시작 시 보내는 이벤트로 활성화 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Movement_GuardStart;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);
}

void UROPGA_Guarding::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC || !HasAuthority(&ActivationInfo))
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 활성화 시점에 이미 가드 상태가 끝났다면(종료 이벤트를 놓친 경우 대비) 바로 종료 */
    if (!IsAvatarActuallyGuarding())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
        return;
    }

    /* 가드 상태 Effect 적용 (State.Guard.Guarding 부여) */
    if (GuardingEffectClass)
    {
        const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(GuardingEffectClass, GetAbilityLevel());
        if (SpecHandle.IsValid())
        {
            GuardingEffectHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
        }
    }
    else
    {
        UE_LOG(LogROPAbility, Warning, TEXT("[UROPGA_Guarding] GuardingEffectClass is not set. State.Guard.Guarding will not be granted."));
    }

    /* 방어 유예가 조회하는 일반 가드 구간 시작 (방금 누른 키로 시작했으면 누른 시각부터) */
    if (UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetAvatarActorFromActorInfo()))
    {
        DefenseWindow->OpenDefenseWindowFromInput(ROPGameplayTags::DefenseWindow_Guard);
        bGuardWindowOpened = true;
    }

    /* 가드 상태 종료 이벤트 대기 */
    UAbilityTask_WaitGameplayEvent* WaitGuardEndTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
        this,
        ROPGameplayTags::Event_Character_Movement_GuardEnd,
        nullptr,
        true,
        true);

    if (WaitGuardEndTask)
    {
        WaitGuardEndTask->EventReceived.AddDynamic(this, &UROPGA_Guarding::OnGuardEndEvent);
        WaitGuardEndTask->ReadyForActivation();
    }
}

void UROPGA_Guarding::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 정상 종료, 취소 모두 가드 상태 Effect를 제거해 태그가 남지 않게 한다 */
        RemoveGuardingEffect();

        /* 일반 가드 구간 끝 */
        if (bGuardWindowOpened)
        {
            if (UROPDefenseWindowComponent* DefenseWindow = UROPGameplayFunctionLibrary::GetDefenseWindowComponent(GetAvatarActorFromActorInfo()))
            {
                DefenseWindow->CloseDefenseWindow(ROPGameplayTags::DefenseWindow_Guard, (bReleasedByInput && !bWasCancelled) ? GuardReleaseLingerTime : 0.f);
            }
            bGuardWindowOpened = false;
        }
        bReleasedByInput = false;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_Guarding::OnGuardEndEvent(FGameplayEventData Payload)
{
    if (IsActive())
    {
        /* 가드 키를 떼서 끝났는지. 키가 눌린 채 끝났으면 공격·회피·피격 등에 끊긴 것이다 */
        bReleasedByInput = !HasMatchingGameplayTag(ROPGameplayTags::State_Guard_InputPress);

        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

bool UROPGA_Guarding::IsAvatarActuallyGuarding() const
{
    AActor* AvatarActor = GetAvatarActorFromActorInfo();
    const UROPCharacterMovementComponent* CharacterMovementComponent =
        IsValid(AvatarActor) ? UROPGameplayFunctionLibrary::GetCharacterMovementComponent(AvatarActor) : nullptr;

    return CharacterMovementComponent &&
        EnumHasAnyFlags(CharacterMovementComponent->GetActiveMovementStateFlags(), EROPMovementStateFlags::Guard);
}

void UROPGA_Guarding::RemoveGuardingEffect()
{
    if (!GuardingEffectHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RemoveActiveGameplayEffect(GuardingEffectHandle);
    }

    GuardingEffectHandle.Invalidate();
}
