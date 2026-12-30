// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_WirePulled.h"
#include <Abilities/Tasks/AbilityTask_ApplyRootMotionMoveToForce.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitDelay.h>
#include <Components/CapsuleComponent.h>
#include <GameFramework/Character.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <LegionArm/ROPLegionArm_PuppetString.h>

UROPGA_WirePulled::UROPGA_WirePulled()
{
    /* 몬스터는 서버가 움직인다. 클라이언트는 복제된 몽타주와 위치를 본다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_WirePulled;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_WirePulled));
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_Hit_WirePulled);

    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_SuperArmor);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Reaction_Hit_WirePulled);
}

void UROPGA_WirePulled::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    Puller = TriggerEventData ? Cast<ACharacter>(TriggerEventData->Instigator.Get()) : nullptr;
    PullingArm = TriggerEventData ? Cast<AROPLegionArm_PuppetString>(TriggerEventData->OptionalObject.Get()) : nullptr;
    UAnimMontage* PulledMontage = FindActionMontage(PulledActionName);
    if (!Puller.IsValid() || !PullingArm.IsValid() || !PulledMontage)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("WirePulled : cannot pull %s (Puller[%s] Arm[%s] Montage[%s])"),
            *GetNameSafe(GetAvatarActorFromActorInfo()), *GetNameSafe(Puller.Get()), *GetNameSafe(PullingArm.Get()), *GetNameSafe(PulledMontage));
        CancelAbility(Handle, ActorInfo, ActivationInfo, true);
        return;
    }

    UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, PulledMontage);
    MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnMontageEnded);
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnMontageEnded);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnMontageEnded);
    MontageTask->ReadyForActivation();

    if (!IsActive())
    {
        return;
    }

    UAbilityTask_WaitDelay* DelayTask = UAbilityTask_WaitDelay::WaitDelay(this, PullingArm->GetPullDelay());
    DelayTask->OnFinish.AddDynamic(this, &ThisClass::StartPull);
    DelayTask->ReadyForActivation();
}

void UROPGA_WirePulled::StartPull()
{
    const ACharacter* Avatar = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    if (!Avatar || !Puller.IsValid() || !PullingArm.IsValid())
    {
        return;
    }

    /* 높이는 자기 높이 그대로 둔다. 걷는 중의 이동이라 바닥은 이동 컴포넌트가 따라간다 */
    const FVector AvatarLocation = Avatar->GetActorLocation();
    FVector PullerLocation = Puller->GetActorLocation();
    PullerLocation.Z = AvatarLocation.Z;

    const FVector ToAvatar = AvatarLocation - PullerLocation;
    const float TouchDistance = Avatar->GetCapsuleComponent()->GetScaledCapsuleRadius() + Puller->GetCapsuleComponent()->GetScaledCapsuleRadius();
    const float EndDistance = FMath::Max(PullingArm->GetPullEndDistance(), TouchDistance);

    /* 이미 그보다 가까이 있으면 옮기지 않는다 (밀려나지 않게) */
    if (ToAvatar.Size() <= EndDistance)
    {
        return;
    }

    const FVector EndLocation = PullerLocation + ToAvatar.GetSafeNormal() * EndDistance;
    UAbilityTask_ApplyRootMotionMoveToForce* MoveTask = UAbilityTask_ApplyRootMotionMoveToForce::ApplyRootMotionMoveToForce(
        this, NAME_None, EndLocation, PullingArm->GetPullDuration(), false, MOVE_Walking, true, nullptr,
        ERootMotionFinishVelocityMode::SetVelocity, FVector::ZeroVector, 0.f);
    MoveTask->ReadyForActivation();

    UE_LOG(LogROPAbility, Verbose, TEXT("WirePulled : %s <- %s (%.0f -> %.0f cm)"), *GetNameSafe(Avatar), *GetNameSafe(Puller.Get()), ToAvatar.Size(), EndDistance);
}

void UROPGA_WirePulled::OnMontageEnded()
{
    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
