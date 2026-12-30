// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPWidgetItemAcquiredPopup.h"
#include <Components/VerticalBox.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <Kismet/GameplayStatics.h>
#include <MVVMGameSubsystem.h>
#include <Sound/SoundBase.h>
#include <TimerManager.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/Widget/ItemAlert/ROPWidgetItemAcquiredEntry.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPWidgetItemAcquiredPopup::NativeConstruct()
{
    Super::NativeConstruct();

    /* 디자이너에 넣어 둔 미리보기용 줄을 지운다 */
    if (Reward)
    {
        Reward->ClearChildren();
    }

    BindViewModel();
}

void UROPWidgetItemAcquiredPopup::NativeDestruct()
{
    UnbindViewModel();
    PendingItems.Reset();

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(ShowIntervalHandle);
    }

    Super::NativeDestruct();
}

void UROPWidgetItemAcquiredPopup::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelItemAcquired::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelItemAcquired>(Collection->FindViewModelInstance(Context));
    }

    if (ViewModel)
    {
        ViewModel->OnItemAcquired.AddUObject(this, &ThisClass::HandleItemAcquired);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("ItemAcquired viewmodel [%s] not found. Widget[%s]"), *ViewModelName.ToString(), *GetName());
    }
}

void UROPWidgetItemAcquiredPopup::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->OnItemAcquired.RemoveAll(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetItemAcquiredPopup::HandleItemAcquired(const FROPAcquiredItemInfo& Info)
{
    /* 같이 얻은 묶음의 첫 아이템에서만 소리를 낸다 (나머지는 대기열·표시 간격 타이머가 살아 있다) */
    const UWorld* World = GetWorld();
    const bool bFirstOfBatch = PendingItems.IsEmpty() && World && !World->GetTimerManager().IsTimerActive(ShowIntervalHandle);
    if (bFirstOfBatch && AcquiredSound)
    {
        UGameplayStatics::PlaySound2D(this, AcquiredSound);
    }

    PendingItems.Add(Info);
    ShowNext();
}

void UROPWidgetItemAcquiredPopup::HandleEntryFinished(UROPWidgetItemAcquiredEntry* Entry)
{
    if (Reward)
    {
        Reward->RemoveChild(Entry);
    }

    ShowNext();
}

void UROPWidgetItemAcquiredPopup::HandleShowInterval()
{
    /* 콜백이 실행되는 동안에도 타이머는 활성 상태로 나오므로 먼저 비운다 */
    ShowIntervalHandle.Invalidate();
    ShowNext();
}

void UROPWidgetItemAcquiredPopup::ShowNext()
{
    if (PendingItems.IsEmpty() || !Reward || Reward->GetChildrenCount() >= MaxVisibleEntries)
    {
        return;
    }

    if (!EntryWidgetClass)
    {
        UE_LOG(LogROPGame, Warning, TEXT("EntryWidgetClass is not set. Widget[%s]"), *GetName());
        PendingItems.Reset();
        return;
    }

    UWorld* World = GetWorld();
    if (!World || World->GetTimerManager().IsTimerActive(ShowIntervalHandle))
    {
        return;
    }

    UROPWidgetItemAcquiredEntry* Entry = CreateWidget<UROPWidgetItemAcquiredEntry>(this, EntryWidgetClass);
    if (!Entry)
    {
        return;
    }

    Entry->OnFinished.BindUObject(this, &ThisClass::HandleEntryFinished);
    Entry->SetItem(PendingItems[0]);
    PendingItems.RemoveAt(0);
    Reward->AddChildToVerticalBox(Entry);

    World->GetTimerManager().SetTimer(ShowIntervalHandle, this, &ThisClass::HandleShowInterval, ShowInterval, false);
}