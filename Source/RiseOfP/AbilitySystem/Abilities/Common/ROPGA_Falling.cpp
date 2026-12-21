// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_Falling.h"
#include <AbilitySystemComponent.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <Animation/AnimMontage.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <GameFramework/Character.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>

bool UROPGA_Falling::IsFallingDebugEnabled()
{
    static const IConsoleVariable* FallingCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Falling"));
    return FallingCVar && FallingCVar->GetInt() != 0;
}

UROPGA_Falling::UROPGA_Falling()
{
    /* 조작 중인 머신이 자기 이동에서 바로 시작하고 서버가 따라간다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

    /* 끝은 각 머신이 자기 착지에서 스스로 낸다 (클라이언트는 서버에 종료를 알리지 않는다) */
    SetServerDrivenEnd(true);

    /* 이동 컴포넌트가 보내는 낙하 시작 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Movement_FallStart;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_Falling));

    /* 낙하 중 상태 태그 (실행 중에만 붙는다) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Reaction_Falling);

    /* 기절·사망 중에는 그 몽타주를 유지한다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);

    /* 떨어지기 시작하면 하던 행동을 끊는다 (공격·회피·무기 교체·상호작용·아이템 사용).
       질주·가드 입력(누르고 있는 상태)과 타겟잠금은 끊지 않는다 : 착지한 뒤 그대로 이어진다.
       낙하 중에는 행동 쪽이 State.Reaction을 발동 차단에 넣어 새로 시작하지 못한다.
       엔진의 CancelAbilitiesWithTag(발동하는 순간 끊음)에 넣지 않고 StartFalling에서 직접 끊는다 :
       서버는 발동 요청을 받은 순간이 아니라 자기 낙하가 시작된 이동에서 끊어야 클라이언트와 같은 이동이 된다 */
    InterruptAbilityTags.AddTag(ROPGameplayTags::Ability_Action_Attack);
    InterruptAbilityTags.AddTag(ROPGameplayTags::Ability_Action_Dodge);
    InterruptAbilityTags.AddTag(ROPGameplayTags::Ability_Action_SwitchWeapon);
    InterruptAbilityTags.AddTag(ROPGameplayTags::Ability_Action_Interact);
    InterruptAbilityTags.AddTag(ROPGameplayTags::Ability_Action_Item);
}

bool UROPGA_Falling::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const
{
    if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload))
    {
        return false;
    }

    /* 액션 그룹에 낙하 몽타주가 있는 캐릭터만 낙하 동작을 한다.
       낙하 피해(UROPGA_FallDamage)도 같은 기준으로 대상을 가린다 */
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    return ActionGroupComponent && ActionGroupComponent->GetMontage(FallingActionName) != nullptr;
}

void UROPGA_Falling::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (!IsActive())
    {
        return;
    }

    NotFallingTime = 0.f;

    /* 착지하면 끝낸다 (이 머신의 이동 컴포넌트가 보내는 이벤트) */
    if (UAbilityTask_WaitGameplayEvent* LandedTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Character_Movement_Landed, nullptr, true, true))
    {
        LandedTask->EventReceived.AddDynamic(this, &ThisClass::OnLanded);
        LandedTask->ReadyForActivation();
    }

    bFallingStarted = false;

    /* 착지 이벤트를 받지 못하는 경우의 안전장치 (서버에 발동 요청이 착지 뒤에 도착한 경우 등) */
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimer(FallingCheckTimerHandle, this, &ThisClass::CheckStillFalling, FallingCheckInterval, true);
    }

    /* 서버의 원격 플레이어 : 발동 요청은 보통 낙하가 시작되는 이동 패킷보다 먼저 도착한다 (서버의 캐릭터는 아직 땅에 있다).
       이때 바로 하던 행동을 끊으면 서버가 클라이언트보다 이동 하나 먼저 루트 모션을 멈춰 속도가 달라지고,
       그 차이가 떨어지는 내내 벌어진다 (2026-12-19 지연 200ms 로그 : 공격 중 낙하에서 이동마다 1.6 cm씩, 15 cm까지).
       클라이언트는 낙하가 시작된 이동을 계산한 뒤에 끊으므로, 그 다음 이동(Reaction 입력 플래그가 처음 실린 이동)을
       서버가 처리하기 직전에 끊으면 같은 이동이 된다.
       (서버 자신의 낙하 시작 이벤트로 맞추면 턱 모서리에서 서버의 감지가 이동 한두 개 늦을 때 어긋난다 :
        같은 날 로그, 대시 중 낙하에서 서버가 대시를 이동 둘 더 재생해 40 cm까지 벌어졌다) */
    WaitingStartCheckCount = 0;

    const bool bServerRemote = ActorInfo && ActorInfo->IsNetAuthority() && !ActorInfo->IsLocallyControlled();
    UROPCharacterMovementComponent* Movement = bServerRemote ? GetROPMovement() : nullptr;
    if (Movement && !Movement->HasServerReactionInput())
    {
        if (IsFallingDebugEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Ability WAIT (client's first move after fall start not received yet)"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()));
        }

        ServerReactionInputHandle = Movement->OnServerReactionInputStarted.AddUObject(this, &ThisClass::OnServerReactionInputStarted);
        return;
    }

    StartFalling();
}

void UROPGA_Falling::OnServerReactionInputStarted()
{
    UnbindServerReactionInput();
    StartFalling();
}

void UROPGA_Falling::UnbindServerReactionInput()
{
    if (!ServerReactionInputHandle.IsValid())
    {
        return;
    }

    if (UROPCharacterMovementComponent* Movement = GetROPMovement())
    {
        Movement->OnServerReactionInputStarted.Remove(ServerReactionInputHandle);
    }
    ServerReactionInputHandle.Reset();
}

UROPCharacterMovementComponent* UROPGA_Falling::GetROPMovement() const
{
    const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    return Character ? Cast<UROPCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
}

void UROPGA_Falling::StartFalling()
{
    if (!IsActive() || bFallingStarted)
    {
        return;
    }
    bFallingStarted = true;

    /* 하던 행동을 끊는다. 엔진이 발동할 때 쓰는 것과 같은 함수라, 조작 중인 클라이언트는 이 취소를 서버에 따로 알리지 않는다
       (UROPAbilitySystemComponent, Cancel For Activation. 서버는 자기 쪽 StartFalling에서 스스로 끊는다) */
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->ApplyAbilityBlockAndCancelTags(GetAssetTags(), this, false, FGameplayTagContainer(), true, InterruptAbilityTags);
    }

    /* 끊은 행동이 끝나면서 이 어빌리티까지 끝냈을 수는 없지만, 이후 처리 전에 한 번 확인한다 */
    if (!IsActive())
    {
        return;
    }

    /* 낙하 몽타주 (Default -> Loop 반복). 어빌리티가 끝나면 몽타주도 멈춘다 */
    UAnimMontage* FallingMontage = FindActionMontage(FallingActionName);
    if (FallingMontage)
    {
        if (UAbilityTask_PlayMontageAndWait* MontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, FallingMontage))
        {
            MontageTask->ReadyForActivation();
        }
    }

    if (IsFallingDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Ability START montage=%s falling=%d"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()),
            *GetNameSafe(FallingMontage), IsAvatarFalling() ? 1 : 0);
    }
}

void UROPGA_Falling::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(FallingCheckTimerHandle);
    }

    UnbindServerReactionInput();

    if (IsFallingDebugEnabled() && IsActive())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Ability END cancelled=%d"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()), bWasCancelled ? 1 : 0);
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_Falling::OnLanded(FGameplayEventData Payload)
{
    EndAbilityNormally();
}

void UROPGA_Falling::CheckStillFalling()
{
    if (!IsActive())
    {
        return;
    }

    /* 서버의 원격 플레이어가 시작을 기다리는 중 : 서버는 이미 낙하 시작을 알렸는데 클라이언트의 플래그가 오지 않는 상태가
       두 번 이어지면 그냥 시작한다 (알림을 놓친 경우의 안전장치) */
    if (!bFallingStarted && HasServerNotifiedFallStart())
    {
        ++WaitingStartCheckCount;
        if (WaitingStartCheckCount >= 2)
        {
            UnbindServerReactionInput();
            StartFalling();
        }
    }

    if (IsAvatarFalling())
    {
        NotFallingTime = 0.f;
        return;
    }

    NotFallingTime += FallingCheckInterval;
    if (NotFallingTime < NotFallingGraceTime)
    {
        return;
    }

    if (IsFallingDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | Ability not falling for %.2f s -> end (no Landed event)"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()), NotFallingTime);
    }

    EndAbilityNormally();
}

bool UROPGA_Falling::HasServerNotifiedFallStart() const
{
    /* 낙하 모드인지가 아니라 "낙하 시작을 알렸는지"로 본다.
       턱 모서리에서는 낙하 모드에 들어간 다음 이동에서야 낙하 시작을 알리는데, 클라이언트는 그 이동에서 시작하기 때문이다
       (낙하 모드로만 보면 서버가 이동 하나 먼저 시작했다 : 2026-12-19 지연 로그) */
    const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    const UROPCharacterMovementComponent* Movement = Character ? Cast<UROPCharacterMovementComponent>(Character->GetCharacterMovement()) : nullptr;
    return Movement ? Movement->HasNotifiedFallStart() : IsAvatarFalling();
}

bool UROPGA_Falling::IsAvatarFalling() const
{
    const ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    const UCharacterMovementComponent* Movement = Character ? Character->GetCharacterMovement() : nullptr;
    return Movement && Movement->IsFalling();
}
