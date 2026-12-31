// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_TravelMotionBase.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerController.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPGA_TravelMotionBase)

UROPGA_TravelMotionBase::UROPGA_TravelMotionBase()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_Travel));

    /* 하던 행동(메뉴를 연 상호작용 포함)을 끊고, 연출하는 동안 행동을 막는다 */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);
    BlockAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);

    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_Travel);
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Invulnerable);
}

void UROPGA_TravelMotionBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC)
    {
        return;
    }

    /* 이동 정지 : 이동 컴포넌트가 이 태그를 감시한다 (조작 중인 머신과 서버가 각자 붙이고 뗀다) */
    ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
    bAddedImmobileTag = true;

    SetLookInputLocked(true);

    /* 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 재생.
       클라이언트는 발동이 지연만큼 늦으므로, 서버의 종료가 먼저 와도 몽타주를 멈추지 않는다 */
    const bool bServer = IsServer();
    UAnimMontage* Montage = FindActionMontage(MotionActionName);
    UE_LOG(LogROPAbility, Log, TEXT("Travel motion [%s] : %s Action[%s] Montage[%s]"),
        bServer ? TEXT("S") : TEXT("C"), *GetName(), *MotionActionName.ToString(), *GetNameSafe(Montage));

    OnMotionStarted();

    if (!Montage)
    {
        if (bServer)
        {
            OnMotionFinished();
        }
        return;
    }

    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, 1.f, NAME_None, bServer);
    if (bServer)
    {
        MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnMotionFinished);
        MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMotionFinished);
        MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMotionFinished);
        MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMotionFinished);
    }
    MontageTask->ReadyForActivation();

    /* 다른 클라이언트가 볼 몽타주 정보는 ASC의 소유 액터(PlayerState)로 복제된다. 접속 직후에는 다음 복제가 몇 초 늦을 수 있어 바로 보낸다 */
    if (bServer)
    {
        if (AActor* OwnerActor = GetOwningActorFromActorInfo())
        {
            OwnerActor->ForceNetUpdate();
        }
    }
}

void UROPGA_TravelMotionBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        SetLookInputLocked(false);

        if (bAddedImmobileTag)
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            }
            bAddedImmobileTag = false;
        }

        /* 어떻게 끝나든 숨은 채로 남기지 않는다 */
        if (HasAuthority(&ActivationInfo))
        {
            SetAvatarHidden(false);
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

#pragma region [Member Functions]
void UROPGA_TravelMotionBase::SetAvatarHidden(bool bHidden) const
{
    AActor* Avatar = GetAvatarActorFromActorInfo();
    if (Avatar && Avatar->IsHidden() != bHidden)
    {
        Avatar->SetActorHiddenInGame(bHidden);
        Avatar->ForceNetUpdate();
    }
}

void UROPGA_TravelMotionBase::FinishMotion()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

bool UROPGA_TravelMotionBase::IsServer() const
{
    return HasAuthority(&CurrentActivationInfo);
}

void UROPGA_TravelMotionBase::SetLookInputLocked(bool bLocked)
{
    const APawn* AvatarPawn = Cast<APawn>(GetAvatarActorFromActorInfo());
    if (bLocked == bLockedLookInput || !AvatarPawn || !AvatarPawn->IsLocallyControlled())
    {
        return;
    }

    if (APlayerController* PlayerController = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr)
    {
        PlayerController->SetIgnoreLookInput(bLocked);
        bLockedLookInput = bLocked;
    }
}
#pragma endregion
