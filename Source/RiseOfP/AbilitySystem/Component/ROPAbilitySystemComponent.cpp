// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilitySystemComponent.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
#include <Engine/World.h>
#include <TimerManager.h>

const FGameplayAbilitySpecHandle UROPAbilitySystemComponent::GrantAbilityFromInfo(const FROPAbilityGrantInfo& AbilityGrantInfo,
    int32 InInputID,
    UObject* InSourceObject)
{
    if (!AbilityGrantInfo.AbilityClass)
    {
        ROP_SUBLOG(LogROPAbilitySystem, Error, TEXT("Invalid Ability Class"));
        return FGameplayAbilitySpecHandle();
    }

    FGameplayAbilitySpec AbilitySpec(AbilityGrantInfo.AbilityClass, AbilityGrantInfo.GrantAbilityLevel, InInputID, InSourceObject);

    /* 부여될 Ability에 지정할 Dynamic Tag 부여 */
    AbilitySpec.GetDynamicSpecSourceTags().AppendTags(AbilityGrantInfo.DynamicAbilityTags);

    return GiveAbility(AbilitySpec);
}

const FActiveGameplayEffectHandle UROPAbilitySystemComponent::ApplyGameplayEffectFromInfo(const FROPApplyGameplayEffectInfo& ApplyGameplayEffectInfo)
{
    if (!ApplyGameplayEffectInfo.ApplyGameplayEffectClass)
    {
        ROP_SUBLOG(LogROPAbilitySystem, Error, TEXT("Invalid GameplayEffect Class"));
        return FActiveGameplayEffectHandle();
    }

    /* SetByCaller 값이 없으면 기존처럼 CDO를 바로 적용 */
    if (ApplyGameplayEffectInfo.SetByCallerMagnitudes.IsEmpty())
    {
        const UGameplayEffect* GameplayEffectCDO = ApplyGameplayEffectInfo.ApplyGameplayEffectClass->GetDefaultObject<UGameplayEffect>();
        checkf(GameplayEffectCDO, TEXT("[%s], Invalid GameplayEffectCDO"), LOG_CALLINFO);

        return ApplyGameplayEffectToSelf(GameplayEffectCDO, ApplyGameplayEffectInfo.Level, MakeEffectContext());
    }

    /* SetByCaller 값이 있으면 Spec을 만들어 주입 후 적용 */
    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(
        ApplyGameplayEffectInfo.ApplyGameplayEffectClass, ApplyGameplayEffectInfo.Level, MakeEffectContext());
    if (!SpecHandle.IsValid())
    {
        return FActiveGameplayEffectHandle();
    }

    SpecHandle.Data->MergeSetByCallerMagnitudes(ApplyGameplayEffectInfo.SetByCallerMagnitudes);
    return ApplyGameplayEffectSpecToSelf(*SpecHandle.Data);
}

void UROPAbilitySystemComponent::OnAbilityInput(const FInputActionValue& InputActionValue, FGameplayTag InputTag, ETriggerEvent InputTrigger)
{
    /* 현재 부여된 Ability List 목록 순회전 LOCK 필수 */
    ABILITYLIST_SCOPE_LOCK();

    /* 현재 부여된 Ability Spec 조회 */
    TArray<FGameplayAbilitySpec>& ActivatableAbilitySpecs = GetActivatableAbilities();

    /* 측정 로그 : 이 입력 태그를 가진 어빌리티가 하나도 없는지 */
    bool bAnyAbilityForInput = false;

    for (FGameplayAbilitySpec& Spec : ActivatableAbilitySpecs)
    {
        /* Ability에 부여된 Dynamic Tag들 중 InputTag가 지정된 Ability만 입력 처리 */
        if (!Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
        {
            continue;
        }

        bAnyAbilityForInput = true;

        const UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.Ability);
        if (!Ability)
        {
            continue;
        }

        /* AbilitySpec 입력 상태 갱신 */
        if (InputTrigger != ETriggerEvent::None &&
            InputTrigger == Ability->GetInputPressedTrigger())
        {
            HeldInputTags.AddTag(InputTag);

            if (!Spec.InputPressed)
            {
                AbilitySpecInputPressed(Spec);
            }
        }
        else if (InputTrigger != ETriggerEvent::None &&
            InputTrigger == Ability->GetInputReleasedTrigger())
        {
            HeldInputTags.RemoveTag(InputTag);

            if (Spec.InputPressed)
            {
                AbilitySpecInputReleased(Spec);
            }
        }

        /* 다른 입력이 새로 눌렸다. ASC가 기억해 둔 선입력은 버린다 (마지막에 누른 입력만 남긴다) */
        if (InputTrigger != ETriggerEvent::None && InputTrigger == Ability->GetActivateInputTrigger() && ReservedInputTag != InputTag)
        {
            ClearReservedInput();
        }

        // 이미 활성화된 Ability에는 입력 전달
        if (Spec.IsActive())
        {
            /* 측정 로그 : 발동 입력이 새 발동이 아니라 실행 중인 어빌리티로 넘어갔다 */
            if (InputTrigger != ETriggerEvent::None && Ability->GetActivateInputTrigger() == InputTrigger)
            {
                ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Input ROUTED %s -> active %s"), *InputTag.ToString(), *GetNameSafe(Spec.GetPrimaryInstance()));
            }

            NotifyInputToActiveAbility(Spec, InputActionValue, InputTag, InputTrigger);
        }
        else
        {
            // 비활성 Ability는 입력 트리거 검사후 Ability 활성화
            if (InputTrigger != ETriggerEvent::None &&
                Ability->GetActivateInputTrigger() == InputTrigger)
            {
                const bool bActivated = TryActivateAbilityByInput(Spec, *Ability, InputTag);
                if (!bActivated)
                {
                    LogAbilityInputFailure(Spec, *Ability, InputTag);
                }

                if (bActivated)
                {
                    ClearReservedInput();
                }
                else if (Ability->ShouldReserveInputWhenBlocked() && IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Reserve))
                {
                    /* 지금은 발동할 수 없지만 실행 중인 어빌리티의 예약 구간이다. 입력을 기억해 두고
                       입력 구간이 열릴 때 다시 시도한다. 실행 중인 어빌리티가 기억해 둔 다른 선입력은 버리게 한다 */
                    ReservedInputTag = InputTag;
                    ReservedInputTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

                    for (FGameplayAbilitySpec& ActiveSpec : ActivatableAbilitySpecs)
                    {
                        if (UROPGameplayAbility* ActiveAbility = ActiveSpec.IsActive() ? Cast<UROPGameplayAbility>(ActiveSpec.GetPrimaryInstance()) : nullptr)
                        {
                            ActiveAbility->ClearReservedInput();
                        }
                    }

                    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("ReservedInput SET %s"), *InputTag.ToString());
                }
            }
        }
    }

    /* 측정 로그 : 눌린 입력을 받을 어빌리티가 없다 (어빌리티 세트에 입력 태그가 빠졌거나 아직 부여되지 않음) */
    if (!bAnyAbilityForInput && InputTrigger == ETriggerEvent::Started)
    {
        ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Input NO ABILITY %s"), *InputTag.ToString());
    }
}

bool UROPAbilitySystemComponent::TryActivateAbilityWithTargetData(const FGameplayTag& InputTag,
    const FGameplayAbilityTargetDataHandle& TargetData)
{
    /* 현재 부여된 Ability List 목록 순회전 LOCK 필수 */
    ABILITYLIST_SCOPE_LOCK();

    for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
        {
            continue;
        }

        /* 이벤트 데이터로 발동하는 어빌리티만. 실행 중이거나 제거 대기 중이면 발동하지 않는다
           (TriggerAbilityFromGameplayEvent는 제거 대기를 검사하지 않는다) */
        const UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.Ability);
        if (!Ability || !Ability->ShouldActivateWithInputEvent()
            || Spec.IsActive() || Spec.PendingRemove || Spec.RemoveAfterActivation)
        {
            continue;
        }

        /* 입력으로 발동할 때와 같이 발동 입력 태그를 남긴다 */
        if (UROPGameplayAbility* PrimaryInstance = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance()))
        {
            PrimaryInstance->SetLastActivationInputTag(InputTag);
        }

        AActor* Avatar = GetAvatarActor();

        FGameplayEventData EventData;
        EventData.EventTag = InputTag;
        EventData.Instigator = Avatar;
        EventData.Target = Avatar;
        EventData.TargetData = TargetData;

        if (TriggerAbilityFromGameplayEvent(Spec.Handle, AbilityActorInfo.Get(), InputTag, &EventData, *this))
        {
            ClearReservedInput();
            return true;
        }
    }

    return false;
}

void UROPAbilitySystemComponent::LogAbilityInputFailure(const FGameplayAbilitySpec& Spec, const UROPGameplayAbility& Ability, const FGameplayTag& InputTag) const
{
    if (!ROPComboNetDebug::IsEnabled())
    {
        return;
    }

    const FGameplayAbilityActorInfo* ActorInfo = AbilityActorInfo.Get();

    /* 발동 조건 (태그 / 비용 / 쿨다운 / 어빌리티 자체 조건). 실패 이유 태그를 같이 받는다 */
    FGameplayTagContainer FailTags;
    const bool bCanActivate = ActorInfo && Ability.CanActivateAbility(Spec.Handle, ActorInfo, nullptr, nullptr, &FailTags);

    /* 이벤트로 발동하는 어빌리티는 이벤트 응답 검사도 한다 (콤보 : 회피 중 공격 구간) */
    bool bRespondsToEvent = true;
    if (ActorInfo && Ability.ShouldActivateWithInputEvent())
    {
        FGameplayEventData EventData;
        EventData.EventTag = InputTag;
        Ability.FillActivationEventData(ActorInfo, EventData); // event data를 사용하는 어빌리티 호출 함수의 로그 출력
        bRespondsToEvent = Ability.ShouldAbilityRespondToEvent(ActorInfo, &EventData);
    }

    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("Input FAILED %s ability=%s canActivate=%d respondEvent=%d pendingRemove=%d tagBlocked=%d fail=[%s] owned=[%s] active=[%s]"),
        *InputTag.ToString(), *GetNameSafe(&Ability),
        bCanActivate ? 1 : 0, bRespondsToEvent ? 1 : 0,
        (Spec.PendingRemove || Spec.RemoveAfterActivation) ? 1 : 0,
        AreAbilityTagsBlocked(Ability.GetAssetTags()) ? 1 : 0,
        *FailTags.ToStringSimple(), *GetOwnedGameplayTags().ToStringSimple(), *DescribeActiveAbilities());
}

FString UROPAbilitySystemComponent::DescribeActiveAbilities() const
{
    FString Result;
    for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        if (!Result.IsEmpty())
        {
            Result += TEXT(", ");
        }

        Result += GetNameSafe(Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get());
    }

    return Result;
}

bool UROPAbilitySystemComponent::TryActivateAbilityByInput(FGameplayAbilitySpec& Spec, const UROPGameplayAbility& Ability, const FGameplayTag& InputTag)
{
    /* 활성화 트리거가된 Input 태그 정보 Ability에 저장(InstancedPerActor가 지정된 Ability만 저장됨) */
    if (UROPGameplayAbility* AbilityPrimaryInstance = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance()))
    {
        AbilityPrimaryInstance->SetLastActivationInputTag(InputTag);
    }

    if (!Ability.ShouldActivateWithInputEvent())
    {
        return TryActivateAbility(Spec.Handle);
    }

    /* 제거 대기 중인 Ability는 발동하지 않는다.
       (TryActivateAbility는 이 검사를 해 주지만 TriggerAbilityFromGameplayEvent는 하지 않는다) */
    if (Spec.PendingRemove || Spec.RemoveAfterActivation)
    {
        return false;
    }

    /* 입력 태그를 이벤트 데이터에 실어 발동한다. 예측 어빌리티면 엔진이 발동 요청과 같은 RPC로
       이벤트 데이터를 서버에 보내므로(ServerTryActivateAbilityWithEventData),
       서버의 ActivateAbility도 TriggerEventData->EventTag로 발동 입력을 알 수 있다. */
    AActor* Avatar = GetAvatarActor();

    FGameplayEventData EventData;
    EventData.EventTag = InputTag;
    EventData.Instigator = Avatar;
    EventData.Target = Avatar;

    /* 어빌리티가 발동 요청에 함께 보낼 값을 채운다 (회피 방향 등) */
    Ability.FillActivationEventData(AbilityActorInfo.Get(), EventData);

    return TriggerAbilityFromGameplayEvent(Spec.Handle, AbilityActorInfo.Get(), InputTag, &EventData, *this);
}

void UROPAbilitySystemComponent::NotifyInputToActiveAbility(FGameplayAbilitySpec& Spec, 
                                                            const FInputActionValue& InputActionValue, 
                                                            const FGameplayTag& InputTag, 
                                                            ETriggerEvent InputTrigger)
{
    if (!Spec.IsActive())
    {
        return;
    }

    // 활성화된 Ability 인스턴스에 입력 이벤트 전달
    const TArray<UGameplayAbility*> AbilityInstances = Spec.GetAbilityInstances();
    for (UGameplayAbility* Instance : AbilityInstances)
    {
        UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Instance);
        if (!Ability || !Ability->IsActive())
        {
            continue;
        }

        Ability->OnNotifyAbilityInput(
            InputActionValue,
            InputTag,
            InputTrigger
        );
    }
}
#pragma region[Ability Client Event]

void UROPAbilitySystemComponent::SendAbilityClientEvent(const FGameplayAbilitySpecHandle& AbilityHandle,
                                                        const FPredictionKey& ActivationPredictionKey,
                                                        const FGameplayTag& EventTag,
                                                        const FInstancedStruct& Payload)
{
    if (!AbilityHandle.IsValid() || !EventTag.IsValid())
    {
        return;
    }

    ServerSendAbilityClientEvent(AbilityHandle, ActivationPredictionKey, EventTag, Payload, ScopedPredictionKey);
}

void UROPAbilitySystemComponent::ServerSendAbilityClientEvent_Implementation(FGameplayAbilitySpecHandle AbilityHandle,
                                                                             FPredictionKey ActivationPredictionKey,
                                                                             FGameplayTag EventTag,
                                                                             const FInstancedStruct& Payload,
                                                                             FPredictionKey EventPredictionKey)
{
    if (!EventTag.IsValid())
    {
        return;
    }

    /* 이 플레이어에게 부여된 어빌리티가 아니면 버린다 */
    const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(AbilityHandle);
    if (!Spec)
    {
        return;
    }

    /* 같은 발동(발동 예측 키가 같음)으로 실행 중인 인스턴스를 찾아 전달한다 */
    const TArray<UGameplayAbility*> AbilityInstances = Spec->GetAbilityInstances();
    for (UGameplayAbility* Instance : AbilityInstances)
    {
        UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Instance);
        if (!Ability || !Ability->IsActive())
        {
            continue;
        }

        if (Ability->GetCurrentActivationInfo().GetActivationPredictionKey() != ActivationPredictionKey)
        {
            continue;
        }

        /* 인스턴스는 있지만 아직 수신 델리게이트를 연결하지 않았다 -> 아래에서 보관 */
        if (!Ability->IsClientEventBound())
        {
            break;
        }

        /* 클라이언트가 연 예측 구간과 같은 키로 처리한다. 콜백 안에서 서버가 한 작업이 클라이언트의 예측과 짝지어진다 */
        FScopedPredictionWindow ScopedPrediction(this, EventPredictionKey);
        Ability->ReceiveClientEvent(EventTag, Payload);
        return;
    }

    /* 받을 쪽이 아직 준비되지 않았다. 보관해 두고 어빌리티가 FlushPendingClientEvents를 부를 때 전달한다 */
    RemoveExpiredPendingAbilityClientEvents();

    if (PendingAbilityClientEvents.Num() >= MaxPendingClientEvents)
    {
        ROP_SUBLOG(LogROPAbilitySystem, Warning, TEXT("Pending ability client events are full. The oldest one is dropped."));
        PendingAbilityClientEvents.RemoveAt(0);
    }

    FROPPendingAbilityClientEvent& PendingEvent = PendingAbilityClientEvents.AddDefaulted_GetRef();
    PendingEvent.AbilityHandle = AbilityHandle;
    PendingEvent.ActivationPredictionKey = ActivationPredictionKey;
    PendingEvent.EventTag = EventTag;
    PendingEvent.Payload = Payload;
    PendingEvent.EventPredictionKey = EventPredictionKey;
    PendingEvent.ReceivedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void UROPAbilitySystemComponent::TakePendingAbilityClientEvents(const FGameplayAbilitySpecHandle& AbilityHandle,
                                                                const FPredictionKey& ActivationPredictionKey,
                                                                TArray<FROPPendingAbilityClientEvent>& OutEvents)
{
    RemoveExpiredPendingAbilityClientEvents();

    /* 받은 순서를 지키며 해당 발동의 이벤트만 옮긴다 */
    for (int32 Index = 0; Index < PendingAbilityClientEvents.Num(); )
    {
        const FROPPendingAbilityClientEvent& PendingEvent = PendingAbilityClientEvents[Index];
        if (PendingEvent.AbilityHandle == AbilityHandle && PendingEvent.ActivationPredictionKey == ActivationPredictionKey)
        {
            OutEvents.Add(PendingEvent);
            PendingAbilityClientEvents.RemoveAt(Index);
        }
        else
        {
            ++Index;
        }
    }
}

void UROPAbilitySystemComponent::ClearPendingAbilityClientEvents(const FGameplayAbilitySpecHandle& AbilityHandle,
                                                                 const FPredictionKey& ActivationPredictionKey)
{
    PendingAbilityClientEvents.RemoveAll([&AbilityHandle, &ActivationPredictionKey](const FROPPendingAbilityClientEvent& PendingEvent)
    {
        return PendingEvent.AbilityHandle == AbilityHandle && PendingEvent.ActivationPredictionKey == ActivationPredictionKey;
    });
}

void UROPAbilitySystemComponent::RemoveExpiredPendingAbilityClientEvents()
{
    const UWorld* World = GetWorld();
    if (!World || PendingAbilityClientEvents.IsEmpty())
    {
        return;
    }

    const double ExpireTime = World->GetTimeSeconds() - PendingClientEventLifetime;
    PendingAbilityClientEvents.RemoveAll([ExpireTime](const FROPPendingAbilityClientEvent& PendingEvent)
    {
        return PendingEvent.ReceivedTime < ExpireTime;
    });
}

#pragma endregion

#pragma region[Ability Server Event]

void UROPAbilitySystemComponent::SendAbilityServerEvent(const FGameplayAbilitySpecHandle& AbilityHandle,
                                                        const FPredictionKey& ActivationPredictionKey,
                                                        const FGameplayTag& EventTag,
                                                        const FInstancedStruct& Payload)
{
    if (!AbilityHandle.IsValid() || !EventTag.IsValid())
    {
        return;
    }

    ClientSendAbilityServerEvent(AbilityHandle, ActivationPredictionKey, EventTag, Payload);
}

void UROPAbilitySystemComponent::ClientSendAbilityServerEvent_Implementation(FGameplayAbilitySpecHandle AbilityHandle,
                                                                             FPredictionKey ActivationPredictionKey,
                                                                             FGameplayTag EventTag,
                                                                             const FInstancedStruct& Payload)
{
    if (!EventTag.IsValid())
    {
        return;
    }

    const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(AbilityHandle);
    if (!Spec)
    {
        return;
    }

    /* 같은 발동(발동 예측 키가 같음)으로 실행 중인 인스턴스를 찾아 전달한다 */
    const TArray<UGameplayAbility*> AbilityInstances = Spec->GetAbilityInstances();
    for (UGameplayAbility* Instance : AbilityInstances)
    {
        UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Instance);
        if (!Ability || !Ability->IsActive())
        {
            continue;
        }

        if (Ability->GetCurrentActivationInfo().GetActivationPredictionKey() != ActivationPredictionKey)
        {
            continue;
        }

        /* 인스턴스는 있지만 아직 수신 델리게이트를 연결하지 않았다 -> 아래에서 보관 */
        if (!Ability->IsServerEventBound())
        {
            break;
        }

        Ability->ReceiveServerEvent(EventTag, Payload);
        return;
    }

    /* 받을 쪽이 아직 준비되지 않았다. 보관해 두고 어빌리티가 FlushPendingServerEvents를 부를 때 전달한다.
       (그 발동이 이미 끝났으면 받을 곳이 없으므로 유효 시간이 지나 버려진다) */
    RemoveExpiredPendingAbilityServerEvents();

    if (PendingAbilityServerEvents.Num() >= MaxPendingClientEvents)
    {
        ROP_SUBLOG(LogROPAbilitySystem, Warning, TEXT("Pending ability server events are full. The oldest one is dropped."));
        PendingAbilityServerEvents.RemoveAt(0);
    }

    FROPPendingAbilityClientEvent& PendingEvent = PendingAbilityServerEvents.AddDefaulted_GetRef();
    PendingEvent.AbilityHandle = AbilityHandle;
    PendingEvent.ActivationPredictionKey = ActivationPredictionKey;
    PendingEvent.EventTag = EventTag;
    PendingEvent.Payload = Payload;
    PendingEvent.ReceivedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
}

void UROPAbilitySystemComponent::TakePendingAbilityServerEvents(const FGameplayAbilitySpecHandle& AbilityHandle,
                                                                const FPredictionKey& ActivationPredictionKey,
                                                                TArray<FROPPendingAbilityClientEvent>& OutEvents)
{
    RemoveExpiredPendingAbilityServerEvents();

    /* 받은 순서를 지키며 해당 발동의 이벤트만 옮긴다 */
    for (int32 Index = 0; Index < PendingAbilityServerEvents.Num(); )
    {
        const FROPPendingAbilityClientEvent& PendingEvent = PendingAbilityServerEvents[Index];
        if (PendingEvent.AbilityHandle == AbilityHandle && PendingEvent.ActivationPredictionKey == ActivationPredictionKey)
        {
            OutEvents.Add(PendingEvent);
            PendingAbilityServerEvents.RemoveAt(Index);
        }
        else
        {
            ++Index;
        }
    }
}

void UROPAbilitySystemComponent::ClearPendingAbilityServerEvents(const FGameplayAbilitySpecHandle& AbilityHandle,
                                                                 const FPredictionKey& ActivationPredictionKey)
{
    PendingAbilityServerEvents.RemoveAll([&AbilityHandle, &ActivationPredictionKey](const FROPPendingAbilityClientEvent& PendingEvent)
    {
        return PendingEvent.AbilityHandle == AbilityHandle && PendingEvent.ActivationPredictionKey == ActivationPredictionKey;
    });
}

void UROPAbilitySystemComponent::RemoveExpiredPendingAbilityServerEvents()
{
    const UWorld* World = GetWorld();
    if (!World || PendingAbilityServerEvents.IsEmpty())
    {
        return;
    }

    const double ExpireTime = World->GetTimeSeconds() - PendingClientEventLifetime;
    PendingAbilityServerEvents.RemoveAll([ExpireTime](const FROPPendingAbilityClientEvent& PendingEvent)
    {
        return PendingEvent.ReceivedTime < ExpireTime;
    });
}

#pragma endregion

#pragma region[Input Window]

bool UROPAbilitySystemComponent::IsAbilityInputWindowOpen(const FGameplayTag& WindowTag) const
{
    if (!WindowTag.IsValid())
    {
        return false;
    }

    for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        const UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance());
        if (Ability && Ability->IsActive() && Ability->IsInputWindowOpen(WindowTag))
        {
            return true;
        }
    }

    return false;
}

void UROPAbilitySystemComponent::NotifyAbilityInputWindowOpened(const FGameplayTag& WindowTag)
{
    /* 서버 : 구간이 열리기를 기다리던 발동 요청 (보관은 서버에만 있다. 없으면 아무것도 하지 않는다) */
    ActivatePendingAbilityActivations();

    /* 조종하는 머신 : 기억해 둔 선입력 */
    RetryReservedInput();
}

#pragma endregion

#pragma region[Reserved Input]

void UROPAbilitySystemComponent::RetryReservedInput()
{
    if (!ReservedInputTag.IsValid())
    {
        return;
    }

    /* 예약 구간이 더 이상 열려 있지 않거나(그 동작이 끝남) 너무 오래된 입력은 버린다 */
    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
    if (!IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Reserve) || (Now - ReservedInputTime) > ReservedInputLifetime)
    {
        ClearReservedInput();
        return;
    }

    const FGameplayTag InputTag = ReservedInputTag;

    ABILITYLIST_SCOPE_LOCK();

    for (FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag) || Spec.IsActive())
        {
            continue;
        }

        const UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.Ability);
        if (!Ability || !Ability->ShouldReserveInputWhenBlocked())
        {
            continue;
        }

        if (TryActivateAbilityByInput(Spec, *Ability, InputTag))
        {
            ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("ReservedInput USE %s waited=%.3f"), *InputTag.ToString(), Now - ReservedInputTime);
            ClearReservedInput();
            return;
        }
    }
}

void UROPAbilitySystemComponent::ClearReservedInput()
{
    ReservedInputTag = FGameplayTag();
    ReservedInputTime = 0.0;
}

#pragma endregion

#pragma region[Cancel For Activation]

void UROPAbilitySystemComponent::ApplyAbilityBlockAndCancelTags(const FGameplayTagContainer& AbilityTags, UGameplayAbility* RequestingAbility, bool bEnableBlockTags, const FGameplayTagContainer& BlockTags, bool bExecuteCancelTags, const FGameplayTagContainer& CancelTags)
{
    /* 발동하는 어빌리티가 다른 어빌리티를 끊는 경우만 표시한다 (종료할 때도 이 함수가 불리지만 그때는 끊지 않는다) */
    const bool bCancelling = bExecuteCancelTags && !CancelTags.IsEmpty();
    if (bCancelling)
    {
        ++CancelForActivationDepth;
    }

    Super::ApplyAbilityBlockAndCancelTags(AbilityTags, RequestingAbility, bEnableBlockTags, BlockTags, bExecuteCancelTags, CancelTags);

    if (bCancelling)
    {
        --CancelForActivationDepth;
    }
}

#pragma endregion

#pragma region[Pending Activation]

void UROPAbilitySystemComponent::InternalServerTryActivateAbility(FGameplayAbilitySpecHandle AbilityToActivate, bool InputPressed, const FPredictionKey& PredictionKey, const FGameplayEventData* TriggerEventData)
{
    /* 지금은 발동할 수 없지만, 서버가 스스로 끝내는 어빌리티가 끝나면 될 수 있는 요청은 잠시 보관한다 */
    if (ShouldHoldAbilityActivation(AbilityToActivate, TriggerEventData) && PendingAbilityActivations.Num() < MaxPendingActivations)
    {
        FROPPendingAbilityActivation& PendingActivation = PendingAbilityActivations.AddDefaulted_GetRef();
        PendingActivation.AbilityHandle = AbilityToActivate;
        PendingActivation.PredictionKey = PredictionKey;
        PendingActivation.bInputPressed = InputPressed;
        PendingActivation.ReceivedTime = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

        if (TriggerEventData)
        {
            PendingActivation.EventData = *TriggerEventData;
            PendingActivation.bHasEventData = true;
        }

        ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("PendingActivation HOLD ability=%s count=%d"),
            *GetNameSafe(FindAbilitySpecFromHandle(AbilityToActivate)->Ability), PendingAbilityActivations.Num());

        UpdatePendingActivationTimer();
        return;
    }

    Super::InternalServerTryActivateAbility(AbilityToActivate, InputPressed, PredictionKey, TriggerEventData);
}

void UROPAbilitySystemComponent::ActivatePendingAbilityActivations()
{
    if (PendingAbilityActivations.IsEmpty() || bActivatingPendingActivations)
    {
        return;
    }

    TGuardValue<bool> ActivatingGuard(bActivatingPendingActivations, true);

    const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;

    /* 발동 도중 새 요청이 보관될 수 있으므로 목록을 꺼내 놓고 처리한다 */
    TArray<FROPPendingAbilityActivation> Activations = MoveTemp(PendingAbilityActivations);
    PendingAbilityActivations.Reset();

    TArray<FROPPendingAbilityActivation> StillWaiting;

    for (const FROPPendingAbilityActivation& PendingActivation : Activations)
    {
        const bool bExpired = (Now - PendingActivation.ReceivedTime) >= PendingActivationWaitTime;

        /* 아직 기다릴 이유가 남아 있고 시간이 남았으면 더 기다린다 */
        if (!bExpired && ShouldHoldAbilityActivation(PendingActivation.AbilityHandle, PendingActivation.bHasEventData ? &PendingActivation.EventData : nullptr))
        {
            StillWaiting.Add(PendingActivation);
            continue;
        }

        ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("PendingActivation RELEASE waited=%.3f expired=%d"),
            Now - PendingActivation.ReceivedTime, bExpired ? 1 : 0);

        /* 평소의 발동 경로로 넘긴다. 여전히 발동할 수 없으면 엔진이 클라이언트에 실패를 알린다 */
        Super::InternalServerTryActivateAbility(PendingActivation.AbilityHandle, PendingActivation.bInputPressed, PendingActivation.PredictionKey,
            PendingActivation.bHasEventData ? &PendingActivation.EventData : nullptr);
    }

    /* 받은 순서 유지 : 더 기다리는 것 → 처리 도중 새로 보관된 것 */
    StillWaiting.Append(MoveTemp(PendingAbilityActivations));
    PendingAbilityActivations = MoveTemp(StillWaiting);

    UpdatePendingActivationTimer();
}

bool UROPAbilitySystemComponent::ShouldHoldAbilityActivation(const FGameplayAbilitySpecHandle& AbilityHandle, const FGameplayEventData* TriggerEventData) const
{
    const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(AbilityHandle);
    if (!Spec || !Spec->Ability)
    {
        return false;
    }

    /* 기다리면 끝날 어빌리티가 없으면 보관할 이유가 없다 */
    if (!HasActiveServerDrivenEndAbility())
    {
        return false;
    }

    /* 같은 어빌리티가 아직 실행 중 (끝난 직후 같은 어빌리티를 다시 발동) */
    if (Spec->IsActive())
    {
        return true;
    }

    const UGameplayAbility* AbilityToCheck = Spec->GetPrimaryInstance() ? Spec->GetPrimaryInstance() : Spec->Ability.Get();

    if (!AbilityToCheck->CanActivateAbility(AbilityHandle, AbilityActorInfo.Get()))
    {
        return true;
    }

    /* 이벤트로 발동하는 요청은 엔진이 발동 조건과 따로 이 검사도 한다 (예 : 회피를 끊는 강공격은 강공격 구간이 열려야 한다).
       같은 프레임에 구간이 하나씩 열리므로, 이 검사를 통과할 때까지 기다린다 */
    return TriggerEventData && !AbilityToCheck->ShouldAbilityRespondToEvent(AbilityActorInfo.Get(), TriggerEventData);
}

bool UROPAbilitySystemComponent::HasActiveServerDrivenEndAbility() const
{
    for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        const UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance());
        if (Ability && Ability->IsActive() && Ability->IsServerDrivenEnd())
        {
            return true;
        }
    }

    return false;
}

void UROPAbilitySystemComponent::UpdatePendingActivationTimer()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    FTimerManager& TimerManager = World->GetTimerManager();
    TimerManager.ClearTimer(PendingActivationTimerHandle);

    if (PendingAbilityActivations.IsEmpty())
    {
        return;
    }

    /* 가장 먼저 받은 요청의 대기 시간이 끝날 때 다시 확인한다 */
    const double Remaining = PendingAbilityActivations[0].ReceivedTime + PendingActivationWaitTime - World->GetTimeSeconds();
    TimerManager.SetTimer(PendingActivationTimerHandle, this, &ThisClass::ActivatePendingAbilityActivations, FMath::Max(static_cast<float>(Remaining), 0.01f), false);
}

#pragma endregion

#pragma region[Move Cancel]

bool UROPAbilitySystemComponent::EndAbilitiesInMoveWindow()
{
    /* 끝내는 도중 목록이 바뀌지 않게 먼저 모은다 */
    TArray<UROPGameplayAbility*, TInlineAllocator<2>> AbilitiesToEnd;

    for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance());
        if (Ability && Ability->IsActive() && Ability->IsInputWindowOpen(ROPGameplayTags::InputWindow_Allow_Move))
        {
            AbilitiesToEnd.Add(Ability);
        }
    }

    for (UROPGameplayAbility* Ability : AbilitiesToEnd)
    {
        Ability->EndByMoveInput();
    }

    return !AbilitiesToEnd.IsEmpty();
}

bool UROPAbilitySystemComponent::EndAbilitiesInGuardWindow()
{
    if (HasUsableReservedInput())
    {
        return false;
    }

    /* 끝내는 도중 목록이 바뀌지 않게 먼저 모은다 */
    TArray<UROPGameplayAbility*, TInlineAllocator<2>> AbilitiesToEnd;

    for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.IsActive())
        {
            continue;
        }

        UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance());
        if (Ability && Ability->IsActive() && Ability->CanEndByGuardInput() && Ability->IsInputWindowOpen(ROPGameplayTags::InputWindow_Apply_Guard))
        {
            AbilitiesToEnd.Add(Ability);
        }
    }

    for (UROPGameplayAbility* Ability : AbilitiesToEnd)
    {
        Ability->EndByGuardInput();
    }

    return !AbilitiesToEnd.IsEmpty();
}

bool UROPAbilitySystemComponent::HasUsableReservedInput() const
{
    const UWorld* World = GetWorld();
    if (!ReservedInputTag.IsValid() || !World)
    {
        return false;
    }

    /* RetryReservedInput이 버릴 입력은 기다리지 않는다 */
    if (!IsAbilityInputWindowOpen(ROPGameplayTags::InputWindow_Reserve) || (World->GetTimeSeconds() - ReservedInputTime) > ReservedInputLifetime)
    {
        return false;
    }

    for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
    {
        if (!Spec.Ability || Spec.IsActive() || !Spec.GetDynamicSpecSourceTags().HasTagExact(ReservedInputTag))
        {
            continue;
        }

        const UGameplayAbility* AbilityToCheck = Spec.GetPrimaryInstance() ? Spec.GetPrimaryInstance() : Spec.Ability.Get();
        if (AbilityToCheck->CheckCost(Spec.Handle, AbilityActorInfo.Get()))
        {
            return true;
        }
    }

    return false;
}

#pragma endregion

#pragma region[Stamina Exhaust Grace]

void UROPAbilitySystemComponent::NotifyStaminaExhausted()
{
    const UWorld* World = GetWorld();
    if (!World || !IsOwnerActorAuthoritative())
    {
        return;
    }

    StaminaExhaustedTime = World->GetTimeSeconds();
    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("StaminaGrace START"));
}

bool UROPAbilitySystemComponent::IsInStaminaExhaustGrace() const
{
    if (StaminaExhaustedTime < 0.0 || !IsOwnerActorAuthoritative())
    {
        return false;
    }

    /* 서버가 직접 조종하는 캐릭터는 스태미나를 늦게 아는 쪽이 없으므로 유예가 필요 없다 */
    if (!AbilityActorInfo.IsValid() || AbilityActorInfo->IsLocallyControlled())
    {
        return false;
    }

    const UWorld* World = GetWorld();
    if (!World || World->GetTimeSeconds() - StaminaExhaustedTime > StaminaExhaustGraceTime)
    {
        return false;
    }

    ROP_COMBO_NET_LOG(GetAvatarActor(), TEXT("StaminaGrace USE elapsed=%.3f"), World->GetTimeSeconds() - StaminaExhaustedTime);
    return true;
}

#pragma endregion
