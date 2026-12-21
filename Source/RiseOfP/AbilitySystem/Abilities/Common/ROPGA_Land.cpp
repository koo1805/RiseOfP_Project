// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Land.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <Animation/AnimMontage.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_TrackInputWindow.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>

bool UROPGA_Land::IsFallingDebugEnabled()
{
    static const IConsoleVariable* FallingCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Falling"));
    return FallingCVar && FallingCVar->GetInt() != 0;
}

UROPGA_Land::UROPGA_Land()
{
    /* 조작 중인 머신이 자기 착지 이동에서 바로 시작하고 서버가 따라간다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    /* 끝은 각 머신이 자기 몽타주 끝(또는 이동 허용 구간의 이동 입력)에서 스스로 낸다 */
    SetServerDrivenEnd(true);

    /* 이동 컴포넌트가 보내는 착지 이벤트로 발동 (EventMagnitude = 떨어진 높이) */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Movement_Landed;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_Land));

    /* 착지 동작 중 상태 태그 (실행 중에만 붙는다) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_Landing);

    /* 기절·사망 중에는 그 몽타주를 유지한다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);

    /* 공격 중에는 착지 동작을 하지 않는다 = 낙하 공격.
       낙하 공격은 같은 착지 이벤트로 자기 몽타주의 착지 섹션(내려찍기)으로 넘어간다 (UROPGA_ComboAttackBase::StartFallAttackLanding).
       일반 공격은 낙하가 시작될 때 낙하 Ability가 끊으므로, 착지 시점에 공격 중인 경우는 낙하 공격뿐이다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_UseAbility_Attack);

    /* 낙하 Ability를 끝낸다. 조작 중인 머신에서는 같은 착지 이벤트로 스스로 끝나지만,
       서버에서는 이 발동 요청이 서버의 착지 이동보다 먼저 도착해 아직 실행 중일 수 있다 */
    CancelAbilitiesWithTag.AddTag(ROPGameplayTags::Ability_Reaction_Falling);
}

bool UROPGA_Land::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const
{
    if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload))
    {
        return false;
    }

    /* 낮은 낙하는 착지 동작 없이 넘어간다 */
    if (!Payload || Payload->EventMagnitude < MinLandingHeight)
    {
        return false;
    }

    /* 착지 몽타주가 없는 캐릭터는 발동하지 않는다 (원작에 낙하·착지 몽타주가 없는 몬스터 : 곰, 리더 등).
       발동했다 바로 끝나기만 해도 State.Reaction.Landing이 한 프레임 붙어 AI 컨트롤러가 트리를 재시작한다
       (2026-12-20 시험 : 구속 곰이 등장 연출 도중 착지하며 트리가 재시작됨) */
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    return ActionGroupComponent
        && (ActionGroupComponent->GetMontage(LightLandActionName) != nullptr || ActionGroupComponent->GetMontage(HeavyLandActionName) != nullptr);
}

void UROPGA_Land::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (!IsActive())
    {
        return;
    }

    /* 떨어진 높이 : 조작 중인 머신의 이동 컴포넌트가 잰 값 (서버는 발동 요청에 실려 온 같은 값을 받는다) */
    const float FallHeight = TriggerEventData ? FMath::Max(0.f, TriggerEventData->EventMagnitude) : 0.f;
    const bool bHeavy = FallHeight >= HeavyLandingHeight;
    const FName ActionName = bHeavy ? HeavyLandActionName : LightLandActionName;

    UAnimMontage* LandMontage = FindActionMontage(ActionName);

    if (IsFallingDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Land START height=%.1f action=%s montage=%s"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()),
            FallHeight, *ActionName.ToString(), *GetNameSafe(LandMontage));
    }

    if (!LandMontage)
    {
        EndAbilityNormally();
        return;
    }

    PendingLandMontage = LandMontage;
    bLandingStarted = false;

    /* 서버의 원격 플레이어 : 발동 요청은 보통 착지 이동 패킷보다 먼저 도착한다 (서버의 캐릭터는 아직 떨어지는 중).
       이때 바로 이동 정지와 몽타주를 시작하면 서버가 클라이언트보다 이동 한두 개 먼저 멈춰 위치가 어긋난다
       (2026-12-19 지연 200ms 로그 : 달리며 떨어진 뒤 1.9 ~ 4.5 cm 보정).
       서버 자신의 착지 이벤트까지 기다렸다 시작하면 클라이언트와 같은 이동에서 시작한다.
       (요청이 착지 이동보다 늦게 온 경우는 이동 패킷에 실린 Immobile 입력 플래그가 그 사이를 메운다) */
    const bool bServerRemote = ActorInfo && ActorInfo->IsNetAuthority() && !ActorInfo->IsLocallyControlled();
    if (bServerRemote && IsAvatarFalling())
    {
        if (IsFallingDebugEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Land WAIT (server still falling)"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()));
        }

        if (UAbilityTask_WaitGameplayEvent* LandedTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Character_Movement_Landed, nullptr, true, true))
        {
            LandedTask->EventReceived.AddDynamic(this, &ThisClass::OnServerLanded);
            LandedTask->ReadyForActivation();
        }

        /* 서버가 착지 이벤트를 보내지 않는 경우의 안전장치 (서버 쪽에서는 낙하 시작으로 치지 않은 낙하 등) */
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimer(LandingWaitTimerHandle, this, &ThisClass::CheckServerLanded, LandingWaitCheckInterval, true);
        }
        return;
    }

    StartLanding();
}

void UROPGA_Land::OnServerLanded(FGameplayEventData Payload)
{
    StartLanding();
}

void UROPGA_Land::CheckServerLanded()
{
    if (IsActive() && !IsAvatarFalling())
    {
        StartLanding();
    }
}

bool UROPGA_Land::IsAvatarFalling() const
{
    const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
    return Movement && Movement->IsFalling();
}

void UROPGA_Land::StartLanding()
{
    if (!IsActive() || bLandingStarted)
    {
        return;
    }
    bLandingStarted = true;

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(LandingWaitTimerHandle);
    }

    UAnimMontage* LandMontage = PendingLandMontage;
    if (!LandMontage)
    {
        EndAbilityNormally();
        return;
    }

    if (IsFallingDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Land BEGIN montage=%s"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()), *GetNameSafe(LandMontage));
    }

    /* 착지 동작 중 걷지 못하게 한다. 이동 컴포넌트가 이 태그를 감시한다 (조작 중인 머신과 서버가 각자 붙이고 뗀다) */
    if (bStopMovement)
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            bAddedImmobileTag = true;
        }
    }

    /* 착지 몽타주의 입력 구간 추적 (이동 허용 구간에서 이동 입력으로 끝내기 등).
       몽타주를 재생하기 전에 만들어 둔다 : 재생 직후 같은 프레임에 구간이 열릴 수 있다 */
    InputWindowTask = UROPAbilityTask_TrackInputWindow::CreateTrackInputWindowTask(this, LandMontage);
    if (InputWindowTask)
    {
        InputWindowTask->ReadyForActivation();
    }

    /* 어빌리티는 블렌드 아웃이 시작될 때가 아니라 몽타주가 완전히 끝났을 때 끝난다 (OnCompleted) */
    LandMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, LandMontage, 1.f, NAME_None, true, 1.f, 0.f, true);
    if (!LandMontageTask)
    {
        EndAbilityNormally();
        return;
    }

    LandMontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnLandMontageFinished);
    LandMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnLandMontageCancelled);
    LandMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnLandMontageCancelled);
    LandMontageTask->ReadyForActivation();
}

void UROPGA_Land::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        if (bAddedImmobileTag)
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
            }
            bAddedImmobileTag = false;
        }

        if (IsFallingDebugEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Land END cancelled=%d"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()), bWasCancelled ? 1 : 0);
        }

        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(LandingWaitTimerHandle);
        }

        InputWindowTask = nullptr;
        LandMontageTask = nullptr;
        PendingLandMontage = nullptr;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UROPGA_Land::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return InputWindowTask && InputWindowTask->IsInputWindowOpen(WindowTag);
}

void UROPGA_Land::OnLandMontageFinished()
{
    EndAbilityNormally();
}

void UROPGA_Land::OnLandMontageCancelled()
{
    /* 다른 몽타주에 끊김 (피격 등) */
    CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
}
