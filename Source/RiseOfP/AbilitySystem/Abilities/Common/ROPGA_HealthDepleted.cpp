// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_HealthDepleted.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <Abilities/Tasks/AbilityTask_PlayMontageAndWait.h>
#include <Abilities/Tasks/AbilityTask_WaitDelay.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <InputActionValue.h>
#include <GameFramework/PlayerState.h>
#include <GameFramework/Pawn.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Player/Input/ROPInputComponent.h>
#include <Player/Input/ROPInputConfig.h>

UROPGA_HealthDepleted::UROPGA_HealthDepleted()
{
    /* 서버가 발동하고 조작 중인 클라이언트도 실행한다 (본인 화면의 기절 몽타주용) */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;

    /* AttributeSet이 체력 0일 때 보내는 이벤트로 발동 */
    FAbilityTriggerData TriggerData;
    TriggerData.TriggerTag = ROPGameplayTags::Event_Character_Health_Depleted;
    TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(TriggerData);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_HealthDepleted));

    /* 기절 중 태그 (실행 중에만 붙고 끝나거나 취소되면 자동으로 빠진다. 다른 클라이언트에도 복제) */
    ActivationOwnedTags.AddTag(ROPGameplayTags::State_Downed);

    /* 쓰러지면 하던 행동(Ability.Action.*)과 타겟잠금을 끊고, 쓰러져 있는 동안 막는다.
       다른 반응(Ability.Reaction.* : 소생, 사망)은 막지 않는다 */
    const FGameplayTagContainer InterruptTags = FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
        ROPGameplayTags::Ability_Action,
        ROPGameplayTags::Ability_Mode_TargetLock,
    });
    CancelAbilitiesWithTag.AppendTags(InterruptTags);
    BlockAbilitiesWithTag.AppendTags(InterruptTags);

    /* 이미 죽었으면 발동하지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
}


void UROPGA_HealthDepleted::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!IsActive() || !ASC)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    DepletedEventData = TriggerEventData ? *TriggerEventData : FGameplayEventData();

    /* 쓰러진 방향 : 이벤트 데이터는 서버와 조작 중인 클라이언트에 같이 오므로 양쪽이 같은 방향을 고른다 */
    FallDirection = UROPGameplayFunctionLibrary::ResolveFallDirection(GetAvatarActorFromActorInfo(), DepletedEventData.Instigator.Get());

    const bool bServer = HasAuthority(&ActivationInfo);

    /* 바로 사망 (몬스터 기본) */
    if (!bWaitForRevive)
    {
        if (bServer)
        {
            SendDeathEvent();

            /* 사망 Ability가 이미 이 Ability를 취소했을 수 있다 */
            if (IsActive())
            {
                EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
            }
        }
        /* 클라이언트는 서버의 종료를 기다린다 */
        return;
    }

    /* ---------- 기절 (플레이어) ---------- */

    /* 쓰러진 방향을 ASC에 남긴다 (서버·조작 중인 클라이언트 각각, 복제 안 함). 소생 Ability가 읽고 뗀다 */
    ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_FallDirection_Front);
    ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_FallDirection_Back);
    ASC->AddLooseGameplayTag(FallDirection);

    /* 셀프 소생 입력은 서버가 붙이는 State.Downed.Settled를 따른다 (조작 중인 머신) */
    if (IsLocallyControlled())
    {
        BindSettledTagEvent();
    }

    /* 기절 몽타주 끝 노티파이 → 자리 잡음 (서버가 State.Downed.Settled 효과 적용, 이후 셀프 소생 가능) */
    bSettled = false;
    if (UAbilityTask_WaitGameplayEvent* SettledTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Character_Downed_Settled, nullptr, true, true))
    {
        SettledTask->EventReceived.AddDynamic(this, &ThisClass::OnDownedSettled);
        SettledTask->ReadyForActivation();
    }

    /* 기절 몽타주 : 서버(다른 클라이언트로 복제)와 조작 중인 클라이언트(본인 화면)에서 각각 재생한다.
       몽타주는 자동 블렌드 아웃이 꺼져 있어 마지막 자세로 멈춰 있다.
       끝나도 Ability는 계속 기절 상태로 남는다 (소생 Ability가 취소하거나 출혈 사망까지) */
    if (UAnimMontage* DownedMontage = FindActionMontage(UROPGameplayFunctionLibrary::MakeDirectionalActionName(DownedActionName, FallDirection)))
    {
        UAbilityTask_PlayMontageAndWait* DownedMontageTask = UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, DownedMontage);
        if (DownedMontageTask)
        {
            /* 끝 노티파이 전에 끊기면 자리 잡음 이벤트가 영영 오지 않아 소생할 수 없게 된다 */
            DownedMontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnDownedMontageInterrupted);
            DownedMontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnDownedMontageInterrupted);
            DownedMontageTask->ReadyForActivation();
        }
    }
    else
    {
        /* 몽타주가 없으면 기다릴 끝이 없으므로 바로 자리 잡음 */
        SettleDowned();
    }

    if (!bServer)
    {
        return;
    }

    /* 출혈 사망 대기 */
    if (BleedOutTime > 0.f)
    {
        if (UAbilityTask_WaitDelay* BleedOutTask = UAbilityTask_WaitDelay::WaitDelay(this, BleedOutTime))
        {
            BleedOutTask->OnFinish.AddDynamic(this, &ThisClass::OnBleedOut);
            BleedOutTask->ReadyForActivation();
        }
    }
}

void UROPGA_HealthDepleted::SendDeathEvent()
{
    FGameplayEventData DeathEventData = DepletedEventData;
    DeathEventData.EventTag = ROPGameplayTags::Event_Character_Death;

    /* 사망 Ability가 몽타주를 고르도록 쓰러진 방향과 기절 여부를 싣는다 */
    DeathEventData.TargetTags.AddTag(FallDirection);
    if (bWaitForRevive)
    {
        DeathEventData.TargetTags.AddTag(ROPGameplayTags::State_Downed);
    }

    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwningActorFromActorInfo(), ROPGameplayTags::Event_Character_Death, DeathEventData);
}

void UROPGA_HealthDepleted::OnBleedOut()
{
    if (!IsActive())
    {
        return;
    }

    /* 사망 Ability가 이 Ability를 취소한다. 취소하지 않는 설정이면 여기서 끝낸다 */
    SendDeathEvent();

    if (IsActive())
    {
        EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
    }
}

void UROPGA_HealthDepleted::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* 소생·사망으로 끝나면 셀프 소생 입력과 자리 잡음 태그를 정리한다 */
        UnbindSettledTagEvent();
        UnbindSelfReviveInput();

        /* 서버 : 자리 잡음 효과 제거 (State.Downed.Settled가 빠지고 복제된다) */
        if (SettledEffectHandle.IsValid())
        {
            if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
            {
                ASC->RemoveActiveGameplayEffect(SettledEffectHandle);
            }
            SettledEffectHandle.Invalidate();
        }
        bSettled = false;
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UROPGA_HealthDepleted::OnDownedSettled(FGameplayEventData Payload)
{
    SettleDowned();
}

void UROPGA_HealthDepleted::OnDownedMontageInterrupted()
{
    SettleDowned();
}

void UROPGA_HealthDepleted::SettleDowned()
{
    if (bSettled || !IsActive())
    {
        return;
    }

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC)
    {
        return;
    }

    bSettled = true;

    /* 자리 잡음 효과 (State.Downed.Settled) : 서버만 적용하고 태그는 복제된다.
       서버 = 셀프 소생 검사, 본인 = 셀프 소생 입력·HUD 안내(태그 이벤트), 다른 클라이언트 = 동료 소생 가능 여부(상호작용 트리거) */
    if (HasAuthority(&CurrentActivationInfo) && SettledEffectClass)
    {
        const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(SettledEffectClass, GetAbilityLevel());
        if (SpecHandle.IsValid())
        {
            SettledEffectHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
        }
    }
}

void UROPGA_HealthDepleted::BindSettledTagEvent()
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC || SettledTagChangedHandle.IsValid())
    {
        return;
    }

    SettledTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::OnSettledTagChanged);

    /* 효과 복제가 이 Ability보다 먼저 왔으면 이미 붙어 있다 */
    if (ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed_Settled))
    {
        BindSelfReviveInput();
    }
}

void UROPGA_HealthDepleted::UnbindSettledTagEvent()
{
    if (!SettledTagChangedHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed_Settled, EGameplayTagEventType::NewOrRemoved).Remove(SettledTagChangedHandle);
    }
    SettledTagChangedHandle.Reset();
}

void UROPGA_HealthDepleted::OnSettledTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    if (NewCount > 0)
    {
        BindSelfReviveInput();
    }
    else
    {
        UnbindSelfReviveInput();
    }
}

void UROPGA_HealthDepleted::BindSelfReviveInput()
{
    if (nullptr == SelfReviveInputConfig || SelfReviveInputHandles.Num() > 0)
    {
        return;
    }

    const APlayerController* PlayerController = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
    UROPInputComponent* InputComponent = UROPGameplayFunctionLibrary::GetInputComponent(PlayerController);
    if (nullptr == InputComponent)
    {
        return;
    }

    /* 입력 설정에서 켠 트리거 이벤트는 모두 받아야 한다 (없는 이벤트를 켜면 바인딩에서 FindChecked 실패) */
    static const FROPInputBindFunctions<ThisClass> SelfReviveInputBindFunctions(
        {
            {ETriggerEvent::Started, &ThisClass::OnSelfReviveInput_Started},
            {ETriggerEvent::Triggered, &ThisClass::OnSelfReviveInput_Triggered},
            {ETriggerEvent::Completed, &ThisClass::OnSelfReviveInput_Completed},
            {ETriggerEvent::Ongoing, &ThisClass::OnSelfReviveInput_Ongoing},
            {ETriggerEvent::Canceled, &ThisClass::OnSelfReviveInput_Canceled},
        }
    );

    InputComponent->BindingInputConfig(SelfReviveInputConfig, this, SelfReviveInputBindFunctions, SelfReviveInputBindFunctions, SelfReviveInputHandles);
}

void UROPGA_HealthDepleted::UnbindSelfReviveInput()
{
    if (nullptr == SelfReviveInputConfig || SelfReviveInputHandles.Num() == 0)
    {
        return;
    }

    /* PIE 종료 등으로 입력 컴포넌트가 없으면 해제할 것도 없다 (UnbindingInputMapping은 서브시스템이 없으면 컨텍스트 제거를 건너뛴다) */
    const APlayerController* PlayerController = CurrentActorInfo ? CurrentActorInfo->PlayerController.Get() : nullptr;
    if (UROPInputComponent* InputComponent = UROPGameplayFunctionLibrary::GetInputComponent(PlayerController))
    {
        InputComponent->UnbindingInputMapping(SelfReviveInputConfig, SelfReviveInputHandles);
    }

    SelfReviveInputHandles.Reset();
}

void UROPGA_HealthDepleted::ForwardSelfReviveInput(const FInputActionValue& InputActionValue, FGameplayTag InInputTag, ETriggerEvent InputTrigger)
{
    if (UROPAbilitySystemComponent* ROPASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
    {
        ROPASC->OnAbilityInput(InputActionValue, InInputTag, InputTrigger);
    }
}
