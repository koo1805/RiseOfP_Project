// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameplayAbility.h"
#include <AbilitySystemComponent.h>
#include <GameplayPrediction.h>
#include <Animation/AnimMontage.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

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

void UROPGameplayAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        /* InstancedPerActor라 인스턴스가 다음 발동에 다시 쓰인다. 이전 발동의 수신 연결이 남지 않게 비운다 */
        OnClientEventReceived.Clear();

        /* 이 발동 앞으로 보관된 클라이언트 이벤트는 더 이상 받을 곳이 없으므로 버린다 */
        if (HasAuthority(&ActivationInfo))
        {
            if (UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(GetAbilitySystemComponentFromActorInfo()))
            {
                ASC->ClearPendingAbilityClientEvents(Handle, ActivationInfo.GetActivationPredictionKey());
            }
        }
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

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
