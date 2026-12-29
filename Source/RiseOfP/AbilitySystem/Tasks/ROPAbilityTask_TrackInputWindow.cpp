// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilityTask_TrackInputWindow.h"
#include <AbilitySystemComponent.h>
#include <Abilities/GameplayAbilityTypes.h>
#include <Animation/AnimMontage.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>

UROPAbilityTask_TrackInputWindow* UROPAbilityTask_TrackInputWindow::CreateTrackInputWindowTask(UGameplayAbility* OwningAbility, const UAnimMontage* TrackedMontage)
{
    UROPAbilityTask_TrackInputWindow* Task = NewAbilityTask<UROPAbilityTask_TrackInputWindow>(OwningAbility);
    Task->TrackedMontage = TrackedMontage;

    return Task;
}

void UROPAbilityTask_TrackInputWindow::Activate()
{
    Super::Activate();

    /* 태그 컨테이너 델리게이트는 하위 태그도 맞춰 주므로 상위 태그(Event.InputWindow) 하나로 Open / Close를 모두 받는다.
       (GenericGameplayEventCallbacks는 보낸 태그와 정확히 같은 태그에 건 것만 호출한다) */
    if (UAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
    {
        InputWindowEventHandle = ASC->AddGameplayEventTagContainerDelegate(
            FGameplayTagContainer(ROPGameplayTags::Event_InputWindow),
            FGameplayEventTagMulticastDelegate::FDelegate::CreateUObject(this, &ThisClass::OnInputWindowEvent));
    }
}

void UROPAbilityTask_TrackInputWindow::OnDestroy(bool bInOwnerFinished)
{
    if (UAbilitySystemComponent* ASC = AbilitySystemComponent.Get())
    {
        ASC->RemoveGameplayEventTagContainerDelegate(FGameplayTagContainer(ROPGameplayTags::Event_InputWindow), InputWindowEventHandle);
    }

    InputWindowEventHandle.Reset();
    OpenInputWindows.Reset();
    TrackedMontage.Reset();

    Super::OnDestroy(bInOwnerFinished);
}

void UROPAbilityTask_TrackInputWindow::SetTrackedMontage(const UAnimMontage* InMontage)
{
    TrackedMontage = InMontage;

    /* 열린 구간은 이전 몽타주(또는 이전 재생)의 것이다. 새로 추적하는 몽타주의 구간만 본다 */
    OpenInputWindows.Reset();
}

bool UROPAbilityTask_TrackInputWindow::IsInputWindowOpen(const FGameplayTag& WindowTag) const
{
    return WindowTag.IsValid() && OpenInputWindows.HasTagExact(WindowTag);
}

void UROPAbilityTask_TrackInputWindow::OnInputWindowEvent(FGameplayTag EventTag, const FGameplayEventData* Payload)
{
    if (!Payload)
    {
        return;
    }

    /* 추적 중인 몽타주가 보낸 이벤트만 받는다 */
    const UAnimMontage* Montage = TrackedMontage.Get();
    if (!Montage || Payload->OptionalObject.Get() != Montage)
    {
        return;
    }

    /* 어떤 구간인지는 InstigatorTags에 들어 있다 (UROPAnimNotifyState_InputWindow) */
    const FGameplayTag WindowTag = Payload->InstigatorTags.First();
    if (!WindowTag.IsValid())
    {
        return;
    }

    if (EventTag == ROPGameplayTags::Event_InputWindow_Close)
    {
        /* 열려 있지 않던 구간의 닫힘(추적을 시작하기 전에 열린 구간 등)은 알리지 않는다 */
        if (!OpenInputWindows.HasTagExact(WindowTag))
        {
            return;
        }

        OpenInputWindows.RemoveTag(WindowTag);

        if (ShouldBroadcastAbilityTaskDelegates())
        {
            OnInputWindowClosed.Broadcast(WindowTag);
        }

        return;
    }

    if (EventTag != ROPGameplayTags::Event_InputWindow_Open)
    {
        return;
    }

    OpenInputWindow(WindowTag);
}

void UROPAbilityTask_TrackInputWindow::OpenInputWindow(const FGameplayTag& WindowTag)
{
    OpenInputWindows.AddTag(WindowTag);

    if (ShouldBroadcastAbilityTaskDelegates())
    {
        OnInputWindowOpened.Broadcast(WindowTag);
    }

    /* 이 구간이 열리기를 기다리던 발동 요청이 있을 수 있다 (서버).
       위 콜백에서 어빌리티가 끝났을 수 있으므로 ASC를 다시 얻는다 */
    if (UROPAbilitySystemComponent* ROPASC = Cast<UROPAbilitySystemComponent>(AbilitySystemComponent.Get()))
    {
        ROPASC->NotifyAbilityInputWindowOpened(WindowTag);
    }
}
