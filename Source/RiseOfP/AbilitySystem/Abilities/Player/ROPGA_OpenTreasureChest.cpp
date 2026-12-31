// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGA_OpenTreasureChest.h"
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <LevelObject/TreasureChest/ROPTreasureChest.h>

#include <MotionWarpingComponent.h>
#include <Character/ROPCharacterBase.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

class UMotionWarpingComponent;

UROPGA_OpenTreasureChest::UROPGA_OpenTreasureChest()
{
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Interact_TreasureChest;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Action_Interact_TreasureChest));
}

void UROPGA_OpenTreasureChest::OnInteract(AActor* Target, const FGameplayEventData& EventData)
{
    bChestOpened = false;

    if (HasAuthority(&CurrentActivationInfo))
    {
        /* 몽타주보다 먼저 선점한다. 실패하면 취소되고, 취소는 클라이언트로 복제된다 */
        AROPTreasureChest* Chest = Cast<AROPTreasureChest>(Target);
        if (!Chest || !Chest->TryClaim(GetAvatarActorFromActorInfo()))
        {
            CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
            return;
        }

        /* 노티파이는 모든 머신에서 실행되지만 여는 것은 서버만 한다 */
        if (UAbilityTask_WaitGameplayEvent* OpenTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_TreasureChest_Open, nullptr, true, true))
        {
            OpenTask->EventReceived.AddDynamic(this, &ThisClass::OnChestOpenEvent);
            OpenTask->ReadyForActivation();
        }
    }

    UAnimMontage* OpenMontage = FindActionMontage(OpenActionName);
    UAbilityTask_PlayMontageAndWait* MontageTask = OpenMontage
        ? UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, OpenMontage)
        : nullptr;

    if (!MontageTask)
    {
        /* 몽타주가 없으면 바로 끝낸다 (서버는 EndAbility에서 상자를 연다) */
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        return;
    }
    
    BeginMoveToStand(Cast<AROPTreasureChest>(Target));

    MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnOpenMontageFinished);
    MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnOpenMontageFinished);
    MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnOpenMontageInterrupted);
    MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnOpenMontageInterrupted);
    MontageTask->ReadyForActivation();
}

void UROPGA_OpenTreasureChest::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        EndMoveToStand();
    }
    
    /* 대상 정보가 Super에서 지워지기 전에 처리한다 */
    if (IsEndAbilityValid(Handle, ActorInfo) && HasAuthority(&ActivationInfo))
    {
        /* 노티파이가 없었으면 정상 종료 시점에 연다 */
        if (!bWasCancelled)
        {
            OpenChest();
        }

        /* 열지 못했으면 다시 닫힘으로 되돌린다 (이미 열렸거나 선점한 본인이 아니면 무시된다) */
        if (AROPTreasureChest* Chest = Cast<AROPTreasureChest>(GetInteractTarget()))
        {
            Chest->ReleaseClaim(GetAvatarActorFromActorInfo());
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_OpenTreasureChest::OnChestOpenEvent(FGameplayEventData Payload)
{
    OpenChest();
}

void UROPGA_OpenTreasureChest::OnOpenMontageFinished()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_OpenTreasureChest::OnOpenMontageInterrupted()
{
    if (IsActive())
    {
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
    }
}

void UROPGA_OpenTreasureChest::OpenChest()
{
    if (bChestOpened)
    {
        return;
    }

    if (!RevalidateTarget())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Open chest skipped : target no longer valid [%s]"), *GetNameSafe(GetInteractTarget()));
        return;
    }

    if (AROPTreasureChest* Chest = Cast<AROPTreasureChest>(GetInteractTarget()))
    {
        bChestOpened = Chest->TryOpen(GetAvatarActorFromActorInfo());
    }
}

void UROPGA_OpenTreasureChest::BeginMoveToStand(AROPTreasureChest* Chest)
{
    AROPCharacterBase* AvatarCharacter = Cast<AROPCharacterBase>(GetAvatarActorFromActorInfo());
    UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(AvatarCharacter);
    if (!Chest || !AvatarCharacter || !MotionWarpingComp || bMovingToStand)
    {
        return;
    }

    const FTransform StandTransform = Chest->GetStandTransform();
    MotionWarpingComp->AddOrUpdateWarpTargetFromLocationAndRotation(StandWarpTargetName, StandTransform.GetLocation(), StandTransform.Rotator());

    /* 손이 뚜껑에 닿는 자리는 캡슐이 상자와 겹치므로, 여는 동안 상자에 막히지 않게 한다 */
    if (UPrimitiveComponent* AvatarRoot = Cast<UPrimitiveComponent>(AvatarCharacter->GetRootComponent()))
    {
        AvatarRoot->IgnoreActorWhenMoving(Chest, true);
    }
    AvatarCharacter->PushMoveCollisionDisable(PassThroughSourceId);

    bMovingToStand = true;
}

void UROPGA_OpenTreasureChest::EndMoveToStand()
{
    if (!bMovingToStand)
    {
        return;
    }
    bMovingToStand = false;

    AROPCharacterBase* AvatarCharacter = Cast<AROPCharacterBase>(GetAvatarActorFromActorInfo());
    if (!AvatarCharacter)
    {
        return;
    }

    if (UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(AvatarCharacter))
    {
        MotionWarpingComp->RemoveWarpTarget(StandWarpTargetName);
    }

    UPrimitiveComponent* AvatarRoot = Cast<UPrimitiveComponent>(AvatarCharacter->GetRootComponent());
    AActor* Chest = GetInteractTarget();
    if (AvatarRoot && Chest)
    {
        AvatarRoot->IgnoreActorWhenMoving(Chest, false);
    }
    AvatarCharacter->PopMoveCollisionDisable(PassThroughSourceId);
}
