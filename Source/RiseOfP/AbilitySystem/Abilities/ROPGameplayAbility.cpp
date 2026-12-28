// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameplayAbility.h"
#include <AbilitySystemComponent.h>
#include <GameplayPrediction.h>
#include <GameplayEffect.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Animation/AnimMontage.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>

UROPGameplayAbility::UROPGameplayAbility()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
}

void UROPGameplayAbility::OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger)
{

}

void UROPGameplayAbility::SetLastActivationInputTag(const FGameplayTag& InputTag)
{
    LastActivationInputTag = InputTag;
}

void UROPGameplayAbility::SetActivateInputTrigger(ETriggerEvent InputTrigger)
{
    ActivateInputTrigger = InputTrigger;
}

void UROPGameplayAbility::SetPressedInputTrigger(ETriggerEvent InputTrigger)
{
    InputPressedTrigger = InputTrigger;
}

void UROPGameplayAbility::SetReleasedInputTrigger(ETriggerEvent InputTrigger)
{
    InputReleasedTrigger = InputTrigger;
}

bool UROPGameplayAbility::HasMatchingGameplayTag(const FGameplayTag& Tag) const
{
    const UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();

    return ASC && ASC->HasMatchingGameplayTag(Tag);
}

void UROPGameplayAbility::PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate, const FGameplayEventData* TriggerEventData)
{
    Super::PreActivate(Handle, ActorInfo, ActivationInfo, OnGameplayAbilityEndedDelegate, TriggerEventData);

    BindStaminaRegenBlockEvent();
}

void UROPGameplayAbility::CancelAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateCancelAbility)
{
    /* 다른 어빌리티가 발동하면서 이 어빌리티를 끊는 중 (조작 중인 클라이언트) : 서버에 알리지 않는다 */
    if (bReplicateCancelAbility && IsInstantiated() && IsPredictingClient())
    {
        const UROPAbilitySystemComponent* ASC = ActorInfo ? Cast<UROPAbilitySystemComponent>(ActorInfo->AbilitySystemComponent.Get()) : nullptr;
        if (ASC && ASC->IsCancellingAbilitiesForActivation())
        {
            bReplicateCancelAbility = false;
        }
    }

    Super::CancelAbility(Handle, ActorInfo, ActivationInfo, bReplicateCancelAbility);
}

void UROPGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    const bool bEndValid = IsEndAbilityValid(Handle, ActorInfo);
    const bool bServer = HasAuthority(&ActivationInfo);

    if (bEndValid)
    {
        /* InstancedPerActor라 인스턴스가 다음 발동에 다시 쓰인다. 이전 발동의 수신 연결이 남지 않게 비운다 */
        OnClientEventReceived.Clear();
        OnServerEventReceived.Clear();

        /* 회복 정지 : 수신 연결을 끊고 적용해 둔 GE를 걷는다 (구간 도중에 끝나도 남지 않게) */
        UnbindStaminaRegenBlockEvent();
        RemoveStaminaRegenBlock();

        /* 이 발동 앞으로 보관된 클라이언트 이벤트는 더 이상 받을 곳이 없으므로 버린다 */
        if (HasAuthority(&ActivationInfo))
        {
            if (UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
            {
                ASC->ClearPendingAbilityClientEvents(Handle, ActivationInfo.GetActivationPredictionKey());
            }
        }
        /* 반대 방향 : 클라이언트가 이 발동 앞으로 보관해 둔 서버 이벤트도 버린다 */
        else if (UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
        {
            ASC->ClearPendingAbilityServerEvents(Handle, ActivationInfo.GetActivationPredictionKey());
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);

    /* 서버 : 이 어빌리티가 끝나기를 기다리며 보관된 발동 요청이 있으면 지금 발동한다.
       (종료가 미뤄진 경우(ScopeLock)에는 아직 실행 중이므로 실제로 끝났을 때만) */
    if (bEndValid && bServer && !IsActive())
    {
        if (UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
        {
            ASC->ActivatePendingAbilityActivations();
        }
    }
}

#pragma region[Cancel Window]

void UROPGameplayAbility::SetActivationCancelWindow(const FGameplayTagContainer& WindowTags, const FGameplayTagContainer& BypassTags)
{
    ActivationCancelWindowTags = WindowTags;
    CancelWindowBypassTags = BypassTags;
}

bool UROPGameplayAbility::IsActivationCancelWindowOpen(const UAbilitySystemComponent& AbilitySystemComponent) const
{
    const UROPAbilitySystemComponent* ROPASC = Cast<UROPAbilitySystemComponent>(&AbilitySystemComponent);
    if (!ROPASC)
    {
        return false;
    }

    for (const FGameplayTag& WindowTag : ActivationCancelWindowTags)
    {
        if (ROPASC->IsAbilityInputWindowOpen(WindowTag))
        {
            return true;
        }
    }

    return false;
}

bool UROPGameplayAbility::DoesAbilitySatisfyTagRequirements(const UAbilitySystemComponent& AbilitySystemComponent, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, OUT FGameplayTagContainer* OptionalRelevantTags) const
{
    /* 클라이언트 : 실행 중인 어빌리티의 발동 태그가 복제로 잠깐 지워졌으면, 있는 것으로 보고 차단 태그를 검사한다 */
    FGameplayTagContainer MissingOwnedTags;
    CollectMissingActivationOwnedTags(AbilitySystemComponent, MissingOwnedTags);

    const bool bBlockedByMissingTags = !MissingOwnedTags.IsEmpty() && !ActivationBlockedTags.IsEmpty() && MissingOwnedTags.HasAny(ActivationBlockedTags);

    /* 평소 검사. 실패 이유 태그는 캔슬 구간으로도 통과하지 못했을 때만 넘겨준다 */
    FGameplayTagContainer FailureTags;
    if (Super::DoesAbilitySatisfyTagRequirements(AbilitySystemComponent, SourceTags, TargetTags, &FailureTags) && !bBlockedByMissingTags)
    {
        return true;
    }

    if (bBlockedByMissingTags)
    {
        FailureTags.AppendTags(MissingOwnedTags.Filter(ActivationBlockedTags));
    }

    /* 캔슬 구간이 열려 있으면 통과시킬 태그를 빼고 다시 검사한다 */
    if (!ActivationCancelWindowTags.IsEmpty() && !CancelWindowBypassTags.IsEmpty())
    {
        const bool bWindowOpen = IsActivationCancelWindowOpen(AbilitySystemComponent);
        const bool bSatisfied = bWindowOpen && SatisfiesTagRequirementsInCancelWindow(AbilitySystemComponent, SourceTags, TargetTags, MissingOwnedTags);

        /* 측정 로그 (ROP.Debug.ComboNet) : 캔슬 구간으로 발동을 시도한 결과 */
        ROP_COMBO_NET_LOG(AbilitySystemComponent.GetAvatarActor(), TEXT("CancelWindow ability=%s windowOpen=%d satisfied=%d fail=%s owned=%s"),
            *GetName(), bWindowOpen ? 1 : 0, bSatisfied ? 1 : 0, *FailureTags.ToStringSimple(), *AbilitySystemComponent.GetOwnedGameplayTags().ToStringSimple());

        if (bSatisfied)
        {
            return true;
        }
    }

    if (OptionalRelevantTags)
    {
        OptionalRelevantTags->AppendTags(FailureTags);
    }

    return false;
}

void UROPGameplayAbility::CollectMissingActivationOwnedTags(const UAbilitySystemComponent& AbilitySystemComponent, FGameplayTagContainer& OutMissingTags) const
{
    /* 서버의 태그는 덮어써지지 않는다 */
    if (AbilitySystemComponent.IsOwnerActorAuthoritative())
    {
        return;
    }

    const FGameplayTagContainer& OwnedTags = AbilitySystemComponent.GetOwnedGameplayTags();

    for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent.GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        const UROPGameplayAbility* ActiveAbility = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance());
        if (!ActiveAbility || !ActiveAbility->IsActive())
        {
            continue;
        }

        for (const FGameplayTag& OwnedTag : ActiveAbility->ActivationOwnedTags)
        {
            if (!OwnedTags.HasTagExact(OwnedTag))
            {
                OutMissingTags.AddTag(OwnedTag);
            }
        }
    }
}

bool UROPGameplayAbility::SatisfiesTagRequirementsInCancelWindow(const UAbilitySystemComponent& AbilitySystemComponent, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, const FGameplayTagContainer& MissingOwnedTags) const
{
    /* 다른 어빌리티가 이 어빌리티의 태그를 막고 있으면(BlockAbilitiesWithTag) 통과하지 못한다 */
    if (AbilitySystemComponent.AreAbilityTagsBlocked(GetAssetTags()))
    {
        return false;
    }

    /* 캐릭터 태그에서 통과시킬 태그(하위 태그 포함)를 뺀 것으로 차단 태그를 검사한다 */
    const FGameplayTagContainer& OwnedTags = AbilitySystemComponent.GetOwnedGameplayTags();

    FGameplayTagContainer CheckedTags = OwnedTags;
    CheckedTags.AppendTags(MissingOwnedTags);
    CheckedTags.RemoveTags(CheckedTags.Filter(CancelWindowBypassTags));

    if (!ActivationBlockedTags.IsEmpty() && CheckedTags.HasAny(ActivationBlockedTags))
    {
        return false;
    }

    /* 나머지 조건은 평소와 같다 */
    if (!ActivationRequiredTags.IsEmpty() && !OwnedTags.HasAll(ActivationRequiredTags))
    {
        return false;
    }

    if (SourceTags)
    {
        if ((!SourceBlockedTags.IsEmpty() && SourceTags->HasAny(SourceBlockedTags)) ||
            (!SourceRequiredTags.IsEmpty() && !SourceTags->HasAll(SourceRequiredTags)))
        {
            return false;
        }
    }

    if (TargetTags)
    {
        if ((!TargetBlockedTags.IsEmpty() && TargetTags->HasAny(TargetBlockedTags)) ||
            (!TargetRequiredTags.IsEmpty() && !TargetTags->HasAll(TargetRequiredTags)))
        {
            return false;
        }
    }

    return true;
}

#pragma endregion

#pragma region[Server Driven End]

void UROPGameplayAbility::EndAbilityNormally()
{
    /* 조작 중인 클라이언트는 알리지 않는다. 서버가 자기 몽타주 끝에서 스스로 끝낸다.
       서버는 지금처럼 클라이언트에 알린다 (클라이언트가 이미 끝냈으면 아무 일도 없다) */
    const bool bReplicateEnd = !(bServerDrivenEnd && IsPredictingClient());

    EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, bReplicateEnd, false);
}

#pragma endregion

#pragma region[Move Cancel]

void UROPGameplayAbility::EndByMoveInput()
{
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("MoveCancel end ability=%s"), *GetName());

    /* 정상 종료와 같은 방식 : 조작 중인 클라이언트는 알리지 않고 끝내고, 서버는 자기 쪽 이동에서 스스로 끝낸다 */
    EndAbilityNormally();
}

void UROPGameplayAbility::EndByGuardInput()
{
    ROP_COMBO_NET_LOG(GetAvatarActorFromActorInfo(), TEXT("GuardCancel end ability=%s"), *GetName());

    /* EndByMoveInput과 같다. 몽타주는 태스크가 어빌리티 종료와 함께 멈춘다 (몽타주의 블렌드 아웃 시간을 따른다) */
    EndAbilityNormally();
}

#pragma endregion

#pragma region[Stamina Regen Block]

void UROPGameplayAbility::BindStaminaRegenBlockEvent()
{
    /* 회복은 서버가 처리한다. GE를 지정하지 않은 어빌리티는 구간을 무시한다 */
    if (!StaminaRegenBlockEffectClass || !IsInstantiated() || !HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC || StaminaRegenBlockEventHandle.IsValid())
    {
        return;
    }

    /* 태그 컨테이너 델리게이트는 하위 태그도 맞춰 주므로 부모 태그 하나로 Open / Close를 함께 받는다 */
    StaminaRegenBlockEventHandle = ASC->AddGameplayEventTagContainerDelegate(
        FGameplayTagContainer(ROPGameplayTags::Event_StaminaRegenBlock),
        FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &ThisClass::OnStaminaRegenBlockEvent));
}

void UROPGameplayAbility::UnbindStaminaRegenBlockEvent()
{
    if (!StaminaRegenBlockEventHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RemoveGameplayEventTagContainerDelegate(FGameplayTagContainer(ROPGameplayTags::Event_StaminaRegenBlock), StaminaRegenBlockEventHandle);
    }

    StaminaRegenBlockEventHandle.Reset();
}

void UROPGameplayAbility::OnStaminaRegenBlockEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
    /* 이 어빌리티가 지금 재생 중인 몽타주가 보낸 구간만 받는다.
       (몽타주를 바꾼 뒤 도착하는 이전 몽타주의 닫힘, 다른 어빌리티가 재생한 몽타주의 구간은 버린다) */
    const UAnimMontage* CurrentAbilityMontage = GetCurrentMontage();
    if (!Payload || !CurrentAbilityMontage || Payload->OptionalObject.Get() != CurrentAbilityMontage)
    {
        return;
    }

    if (EventTag == ROPGameplayTags::Event_StaminaRegenBlock_Close)
    {
        RemoveStaminaRegenBlock();
        return;
    }

    if (EventTag != ROPGameplayTags::Event_StaminaRegenBlock_Open || !StaminaRegenBlockEffectClass)
    {
        return;
    }

    /* 이미 적용 중이면 그대로 둔다 */
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC || StaminaRegenBlockHandle.IsValid())
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(StaminaRegenBlockEffectClass, GetAbilityLevel());
    if (SpecHandle.IsValid())
    {
        StaminaRegenBlockHandle = ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
    }
}

void UROPGameplayAbility::RemoveStaminaRegenBlock()
{
    if (!StaminaRegenBlockHandle.IsValid())
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->RemoveActiveGameplayEffect(StaminaRegenBlockHandle);
    }

    StaminaRegenBlockHandle.Invalidate();
}

#pragma endregion

#pragma region[Action Montage]

UAnimMontage* UROPGameplayAbility::FindActionMontage(const FName& ActionName) const
{
    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(GetAvatarActorFromActorInfo());

    return ActionGroupComponent ? ActionGroupComponent->GetMontage(ActionName) : nullptr;
}

#pragma endregion

#pragma region[Client Event]

bool UROPGameplayAbility::IsClientEventBound() const
{
    return OnClientEventReceived.IsBound();
}

void UROPGameplayAbility::ReceiveClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    OnClientEventReceived.Broadcast(EventTag, Payload);
}

bool UROPGameplayAbility::SendClientEventToServer(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    if (!IsActive() || !EventTag.IsValid())
    {
        return false;
    }

    /* 서버 자신이거나 조작 중인 클라이언트가 아니면 보낼 곳이 없다 */
    if (!IsPredictingClient())
    {
        return false;
    }

    UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
    if (!ASC)
    {
        return false;
    }

    /* 호출하는 쪽이 예측 구간을 열어 두지 않았으면 전송하는 동안만 새로 연다 */
    TOptional<FScopedPredictionWindow> OwnPredictionWindow;
    if (!ASC->ScopedPredictionKey.IsValidKey())
    {
        OwnPredictionWindow.Emplace(ASC, true);
    }

    ASC->SendAbilityClientEvent(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(), EventTag, Payload);

    return true;
}

void UROPGameplayAbility::FlushPendingClientEvents()
{
    if (!IsActive() || !HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
    if (!ASC)
    {
        return;
    }

    TArray<FROPPendingAbilityClientEvent> PendingEvents;
    ASC->TakePendingAbilityClientEvents(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(), PendingEvents);

    for (const FROPPendingAbilityClientEvent& PendingEvent : PendingEvents)
    {
        /* 콜백에서 어빌리티가 끝났으면 나머지는 버린다 */
        if (!IsActive())
        {
            break;
        }

        /* 클라이언트가 그 이벤트와 함께 연 예측 구간의 키로 처리한다 */
        FScopedPredictionWindow ScopedPrediction(ASC, PendingEvent.EventPredictionKey);
        ReceiveClientEvent(PendingEvent.EventTag, PendingEvent.Payload);
    }
}

#pragma endregion

#pragma region[Server Event]

bool UROPGameplayAbility::IsServerEventBound() const
{
    return OnServerEventReceived.IsBound();
}

void UROPGameplayAbility::ReceiveServerEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    OnServerEventReceived.Broadcast(EventTag, Payload);
}

bool UROPGameplayAbility::SendServerEventToClient(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    if (!IsActive() || !EventTag.IsValid())
    {
        return false;
    }

    /* 서버가 아니거나, 서버가 직접 조종하는 캐릭터면 받을 클라이언트가 없다 */
    if (!HasAuthority(&CurrentActivationInfo) || IsLocallyControlled())
    {
        return false;
    }

    UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
    if (!ASC)
    {
        return false;
    }

    ASC->SendAbilityServerEvent(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(), EventTag, Payload);

    return true;
}

void UROPGameplayAbility::FlushPendingServerEvents()
{
    if (!IsActive() || HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo());
    if (!ASC)
    {
        return;
    }

    TArray<FROPPendingAbilityClientEvent> PendingEvents;
    ASC->TakePendingAbilityServerEvents(CurrentSpecHandle, CurrentActivationInfo.GetActivationPredictionKey(), PendingEvents);

    for (const FROPPendingAbilityClientEvent& PendingEvent : PendingEvents)
    {
        /* 콜백에서 어빌리티가 끝났으면 나머지는 버린다 */
        if (!IsActive())
        {
            break;
        }

        ReceiveServerEvent(PendingEvent.EventTag, PendingEvent.Payload);
    }
}

#pragma endregion
