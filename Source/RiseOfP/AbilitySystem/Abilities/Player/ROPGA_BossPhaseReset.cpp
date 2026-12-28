// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_BossPhaseReset.h"
#include <AbilitySystemComponent.h>
#include <Components/CapsuleComponent.h>
#include <Components/SceneComponent.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <GameFramework/PlayerController.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPGA_BossPhaseReset)

UROPGA_BossPhaseReset::UROPGA_BossPhaseReset()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_BossPhaseReset));

    /* 게임모드가 보스를 바꾸는 순간 보내는 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_BossPhaseReset;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    /* 하던 행동을 끊고, 다시 서는 동안 행동을 막는다 (쓰러진 플레이어의 기절 Ability는 Action이 아니라 그대로다) */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);
    BlockAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);

    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_BossPhaseReset);
}

void UROPGA_BossPhaseReset::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    const USceneComponent* ResetPoint = TriggerEventData ? Cast<USceneComponent>(TriggerEventData->OptionalObject.Get()) : nullptr;
    if (!IsActive() || !ASC || !ResetPoint)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Boss phase reset : invalid activation (Point[%s])"), *GetNameSafe(ResetPoint));
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    /* 이동 정지 : 이동 컴포넌트가 이 태그를 감시한다 (조작 중인 머신과 서버가 각자 붙이고 뗀다) */
    ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
    bAddedImmobileTag = true;

    SetLookInputLocked(true);

    MoveToResetPoint(ResetPoint);

    /* 끝내는 것은 서버 (클라이언트는 서버의 종료를 기다린다) */
    if (!HasAuthority(&ActivationInfo))
    {
        return;
    }

    UWorld* World = GetWorld();
    AROPGSInGame* InGameGS = World ? World->GetGameState<AROPGSInGame>() : nullptr;
    if (!InGameGS || !InGameGS->IsBossPhaseBlackout())
    {
        /* 암전 중이 아니다 → 기다릴 것이 없다 */
        FinishReset();
        return;
    }

    BoundGameState = InGameGS;
    BlackoutChangedHandle = InGameGS->OnBossPhaseBlackoutChanged.AddUObject(this, &ThisClass::HandleBossPhaseBlackoutChanged);
    World->GetTimerManager().SetTimer(MaxDurationTimerHandle, this, &ThisClass::HandleMaxDurationElapsed, MaxDuration, false);
}

void UROPGA_BossPhaseReset::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (AROPGSInGame* InGameGS = BoundGameState.Get())
        {
            InGameGS->OnBossPhaseBlackoutChanged.Remove(BlackoutChangedHandle);
        }
        BlackoutChangedHandle.Reset();
        BoundGameState.Reset();

        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(MaxDurationTimerHandle);
        }

        SetLookInputLocked(false);

        if (bAddedImmobileTag)
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            }
            bAddedImmobileTag = false;
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

#pragma region [Member Functions]
void UROPGA_BossPhaseReset::MoveToResetPoint(const USceneComponent* ResetPoint)
{
    ACharacter* AvatarCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    if (!AvatarCharacter || !ResetPoint)
    {
        return;
    }

    /* 자리는 바닥 높이에 놓는다 → 캡슐 절반 높이만큼 올린다 */
    const FTransform PointTransform = ResetPoint->GetComponentTransform();
    const FRotator Facing(0.f, PointTransform.Rotator().Yaw, 0.f);
    const FVector Location = PointTransform.GetLocation() + FVector(0.f, 0.f, AvatarCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());

    AvatarCharacter->GetCharacterMovement()->StopMovementImmediately();
    const bool bTeleported = AvatarCharacter->TeleportTo(Location, Facing, false, true);

    /* 조작 중인 머신 : 시점도 같은 방향으로 (화면이 밝아졌을 때 보스방 안쪽을 보게) */
    if (IsLocallyControlledAvatar())
    {
        if (AController* Controller = AvatarCharacter->GetController())
        {
            Controller->SetControlRotation(Facing);
        }
    }

    UE_LOG(LogROPAbility, Log, TEXT("Boss phase reset [%s] : Avatar[%s] Point[%s] Location[%s] Yaw[%.1f] Teleported[%d]"),
        HasAuthority(&CurrentActivationInfo) ? TEXT("S") : TEXT("C"), *GetNameSafe(AvatarCharacter), *GetNameSafe(ResetPoint),
        *Location.ToCompactString(), Facing.Yaw, bTeleported);
}

void UROPGA_BossPhaseReset::SetLookInputLocked(bool bLocked)
{
    if (bLocked == bLockedLookInput || !IsLocallyControlledAvatar())
    {
        return;
    }

    if (APlayerController* PlayerController = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr)
    {
        PlayerController->SetIgnoreLookInput(bLocked);
        bLockedLookInput = bLocked;
    }
}

void UROPGA_BossPhaseReset::HandleBossPhaseBlackoutChanged(bool bBlackout)
{
    if (!bBlackout)
    {
        FinishReset();
    }
}

void UROPGA_BossPhaseReset::HandleMaxDurationElapsed()
{
    UE_LOG(LogROPAbility, Warning, TEXT("Boss phase reset : blackout did not end in %.1fs. Ending (Avatar[%s])"), MaxDuration, *GetNameSafe(GetAvatarActorFromActorInfo()));
    FinishReset();
}

void UROPGA_BossPhaseReset::FinishReset()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

bool UROPGA_BossPhaseReset::IsLocallyControlledAvatar() const
{
    const APawn* AvatarPawn = Cast<APawn>(GetAvatarActorFromActorInfo());
    return AvatarPawn && AvatarPawn->IsLocallyControlled();
}
#pragma endregion
