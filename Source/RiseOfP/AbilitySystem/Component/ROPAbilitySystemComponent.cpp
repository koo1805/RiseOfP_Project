// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilitySystemComponent.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>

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
    for (FGameplayAbilitySpec& Spec : ActivatableAbilitySpecs)
    {
        /* Ability에 부여된 Dynamic Tag들 중 InputTag가 지정된 Ability만 입력 처리 */
        if (!Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
        {
            continue;
        }

        const UROPGameplayAbility* Ability = Cast<UROPGameplayAbility>(Spec.Ability);
        if (!Ability)
        {
            continue;
        }

        /* AbilitySpec 입력 상태 갱신 */
        if (InputTrigger != ETriggerEvent::None &&
            InputTrigger == Ability->GetInputPressedTrigger())
        {
            if (!Spec.InputPressed)
            {
                AbilitySpecInputPressed(Spec);
            }
        }
        else if (InputTrigger != ETriggerEvent::None &&
            InputTrigger == Ability->GetInputReleasedTrigger())
        {
            if (Spec.InputPressed)
            {
                AbilitySpecInputReleased(Spec);
            }
        }

        // 이미 활성화된 Ability에는 입력 전달
        if (Spec.IsActive())
        {
            NotifyInputToActiveAbility(Spec, InputActionValue, InputTag, InputTrigger);
        }
        else
        {
            // 비활성 Ability는 입력 트리거 검사후 Ability 활성화
            if (InputTrigger != ETriggerEvent::None &&
                Ability->GetActivateInputTrigger() == InputTrigger)
            {
                /* 활성화 트리거가된 Input 태그 정보 Ability에 저장(InstancedPerActor가 지정된 Ability만 저장됨) */
                if (UROPGameplayAbility* AbilityPrimaryInstance = Cast<UROPGameplayAbility>(Spec.GetPrimaryInstance()))
                {
                    AbilityPrimaryInstance->SetLastActivationInputTag(InputTag);
                }

                if (Ability->ShouldActivateWithInputEvent())
                {
                    /* 제거 대기 중인 Ability는 발동하지 않는다.
                       (TryActivateAbility는 이 검사를 해 주지만 TriggerAbilityFromGameplayEvent는 하지 않는다) */
                    if (Spec.PendingRemove || Spec.RemoveAfterActivation)
                    {
                        continue;
                    }

                    /* 입력 태그를 이벤트 데이터에 실어 발동한다. 예측 어빌리티면 엔진이 발동 요청과 같은 RPC로
                       이벤트 데이터를 서버에 보내므로(ServerTryActivateAbilityWithEventData),
                       서버의 ActivateAbility도 TriggerEventData->EventTag로 발동 입력을 알 수 있다. */
                    AActor* Avatar = GetAvatarActor();

                    FGameplayEventData EventData;
                    EventData.EventTag = InputTag;
                    EventData.Instigator = Avatar;
                    EventData.Target = Avatar;

                    TriggerAbilityFromGameplayEvent(Spec.Handle, AbilityActorInfo.Get(), InputTag, &EventData, *this);
                }
                else
                {
                    TryActivateAbility(Spec.Handle);
                }
            }
        }
    }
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
