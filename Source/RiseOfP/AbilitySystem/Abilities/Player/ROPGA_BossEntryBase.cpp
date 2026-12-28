// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_BossEntryBase.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerController.h>
#include <LevelObject/BossGate/ROPBossGate.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPGA_BossEntryBase::UROPGA_BossEntryBase()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_BossEntry));

    /* 쓰러져 있으면 입장하지 않는다 (게임모드가 먼저 걸러 준다) */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);

    /* 하던 행동을 끊고, 입장하는 동안 행동을 막는다 */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);
    BlockAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Action);

    /* 입장 동작 중 상태 태그 (실행 중에만 붙는다).
       이동 컴포넌트가 이 태그가 붙어 있는 동안 + 빠진 직후 잠깐 클라이언트 위치를 한도 안에서 받아들인다 (서버가 먼저 몽타주를 시작한다) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_BossEntry);
}

void UROPGA_BossEntryBase::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    AROPBossGate* EntryGate = TriggerEventData ? const_cast<AROPBossGate*>(Cast<AROPBossGate>(TriggerEventData->OptionalObject.Get())) : nullptr;
    if (!IsActive() || !ASC || !EntryGate)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Boss entry : invalid activation (Gate[%s])"), *GetNameSafe(EntryGate));
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    Gate = EntryGate;
    bEntryInterrupted = false;

    /* 이동 정지 : 이동 컴포넌트가 이 태그를 감시한다 (조작 중인 머신과 서버가 각자 붙이고 뗀다. 몽타주 루트 모션은 적용된다) */
    ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
    bAddedImmobileTag = true;

    SetLookInputLocked(true);

    StartEntry(*TriggerEventData);
}

void UROPGA_BossEntryBase::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (Gate.IsValid())
        {
            CleanupEntry();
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

        /* 서버 : 이 플레이어의 입장 동작이 끝났다(끊긴 경우 포함)고 막에 알린다 → 막의 이벤트를 받은 게임모드가 참가자에서 뺀다 */
        if (HasAuthority(&ActivationInfo))
        {
            if (AROPBossGate* EntryGate = Gate.Get())
            {
                EntryGate->NotifyEntryFinished(GetAvatarActorFromActorInfo(), bWasCancelled || bEntryInterrupted);
            }
        }

        Gate.Reset();
        EntryMontageTask = nullptr;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

#pragma region [Member Functions]
UAbilityTask_PlayMontageAndWait* UROPGA_BossEntryBase::PlayEntryMontage(const FName& ActionName, bool bLooping)
{
    const bool bServer = IsServer();

    /* 앞서 재생한 몽타주 : 새 몽타주에 밀려 끊기는 것을 "끊김"으로 받지 않게 연결을 풀고 태스크를 끝낸다 */
    if (EntryMontageTask)
    {
        EntryMontageTask->OnCompleted.RemoveAll(this);
        EntryMontageTask->OnBlendOut.RemoveAll(this);
        EntryMontageTask->OnInterrupted.RemoveAll(this);
        EntryMontageTask->OnCancelled.RemoveAll(this);
        EntryMontageTask->EndTask();
        EntryMontageTask = nullptr;
    }

    /* 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 처음부터 재생.
       끝까지 재생되는 몽타주 : 클라이언트는 발동이 지연만큼 늦으므로, 서버 종료가 먼저 와도 끊기지 않게 멈추지 않는다.
       반복되는 몽타주 : 태스크가 끝날 때(Ability 종료, 다음 몽타주로 넘어감) 어느 머신에서든 멈춘다 */
    const bool bStopWhenTaskEnds = bServer || bLooping;
    UAnimMontage* Montage = FindActionMontage(ActionName);
    UAbilityTask_PlayMontageAndWait* MontageTask = Montage
        ? UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, Montage, 1.f, NAME_None, bStopWhenTaskEnds)
        : nullptr;
    if (!MontageTask)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Boss entry : montage not found (Action[%s])"), *ActionName.ToString());

        /* 몽타주가 없으면 서버가 바로 끝낸다 (클라이언트는 서버의 종료를 기다린다) */
        if (bServer)
        {
            bEntryInterrupted = true;
            EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
        }
        return nullptr;
    }

    /* 종료는 서버가 자기 몽타주 기준으로 한다 */
    if (bServer)
    {
        MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnEntryMontageFinished);
        MontageTask->OnBlendOut.AddDynamic(this, &ThisClass::OnEntryMontageFinished);
        MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnEntryMontageInterrupted);
        MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnEntryMontageInterrupted);
    }

    EntryMontageTask = MontageTask;
    MontageTask->ReadyForActivation();

    /* 다른 클라이언트가 볼 몽타주 정보는 ASC의 소유 액터(PlayerState)로 복제된다. 엔진은 몽타주를 재생할 때 아바타(캐릭터)만
       바로 복제하게 하고 소유 액터는 다음 검토 시각을 기다린다 → 접속 직후에는 몇 초씩 늦을 수 있어 바로 보낸다 */
    if (bServer)
    {
        if (AActor* OwnerActor = GetOwningActorFromActorInfo())
        {
            OwnerActor->ForceNetUpdate();
        }
    }
    return MontageTask;
}

bool UROPGA_BossEntryBase::IsServer() const
{
    return HasAuthority(&CurrentActivationInfo);
}

bool UROPGA_BossEntryBase::IsLocallyControlledAvatar() const
{
    const APawn* AvatarPawn = Cast<APawn>(GetAvatarActorFromActorInfo());
    return AvatarPawn && AvatarPawn->IsLocallyControlled();
}

void UROPGA_BossEntryBase::SetLookInputLocked(bool bLocked)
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

void UROPGA_BossEntryBase::OnEntryMontageFinished()
{
    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_BossEntryBase::OnEntryMontageInterrupted()
{
    if (IsActive())
    {
        bEntryInterrupted = true;
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}
#pragma endregion
