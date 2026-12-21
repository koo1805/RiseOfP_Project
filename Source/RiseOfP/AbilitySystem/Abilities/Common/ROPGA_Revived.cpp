// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Revived.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPGA_Revived::UROPGA_Revived()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 (본인 화면의 일어나는 몽타주용) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    /* 살려 주는 쪽이 보내는 소생 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Revive;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_Revived));

    /* 기절 중일 때만, 죽었으면 안 된다 (서버에서 검사) */
    ActivationRequiredTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);

    /* 기절을 끝낸다 (체력 0 처리 Ability가 끝나면서 State.Downed가 빠진다) */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Reaction_HealthDepleted);

    /* 일어나는 동안 행동을 막는다 */
    BlockAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);

    /* 일어나는 중 상태 태그 (실행 중에만 붙는다).
       이동 컴포넌트가 이 태그가 붙어 있는 동안 + 빠진 직후 잠깐 클라이언트 위치를 한도 안에서 받아들인다 :
       서버가 먼저 일어나는 몽타주(루트 모션)를 시작하고 클라이언트는 지연만큼 늦게 시작해 이동마다 위치가 어긋나기 때문이다 */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_GettingUp);
}

void UROPGA_Revived::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    const bool bServer = HasAuthority(&ActivationInfo);

    /* 체력 회복 (서버). 기절 Ability는 발동 단계에서 이미 취소되어 State.Downed가 빠진 상태다 */
    if (bServer && ReviveEffectClass)
    {
        const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(ReviveEffectClass, GetAbilityLevel());
        if (SpecHandle.IsValid())
        {
            ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
        }
    }

    /* 일어나는 몽타주 : 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 재생.
       클라이언트는 발동이 지연만큼 늦으므로, 서버 종료가 먼저 와도 몽타주가 끊기지 않게 bStopWhenAbilityEnds = false */
    /* 쓰러진 방향 : 체력 0 처리 Ability가 ASC에 남긴 태그를 읽고 뗀다 (없으면 Front) */
    const FGameplayTag FallDirection = ASC->HasMatchingGameplayTag(ROPGameplayTags::State_FallDirection_Back)
        ? ROPGameplayTags::State_FallDirection_Back
        : ROPGameplayTags::State_FallDirection_Front;
    ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_FallDirection_Front);
    ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_FallDirection_Back);

    UAnimMontage* GetUpMontage = FindActionMontage(UROPGameplayFunctionLibrary::MakeDirectionalActionName(GetUpActionName, FallDirection));
    UAbilityTask_PlayMontageAndWait* GetUpTask = GetUpMontage
        ? UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, GetUpMontage, 1.f, NAME_None, bServer)
        : nullptr;

    if (!GetUpTask)
    {
        /* 몽타주가 없으면 서버가 바로 끝낸다 (클라이언트는 서버의 종료를 기다린다) */
        if (bServer)
        {
            EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
        }
        return;
    }

    /* 종료는 서버가 자기 몽타주 기준으로 한다 */
    if (bServer)
    {
        GetUpTask->OnCompleted.AddDynamic(this, &ThisClass::OnGetUpMontageFinished);
        GetUpTask->OnBlendOut.AddDynamic(this, &ThisClass::OnGetUpMontageFinished);
        GetUpTask->OnInterrupted.AddDynamic(this, &ThisClass::OnGetUpMontageFinished);
        GetUpTask->OnCancelled.AddDynamic(this, &ThisClass::OnGetUpMontageFinished);
    }
    GetUpTask->ReadyForActivation();
}

void UROPGA_Revived::OnGetUpMontageFinished()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}
