// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetFableGauge.h"
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelPlayerStatus.h>
#include <UI/Widget/HUD/ROPWidgetFableGaugeItem.h>
#include <AbilitySystem/Attributes/ROPAttributeSetPlayer.h>

void UROPWidgetFableGauge::NativeConstruct()
{
    Super::NativeConstruct();

    CollectUnits();
    BindViewModel();
    Refresh();
}

void UROPWidgetFableGauge::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

void UROPWidgetFableGauge::CollectUnits()
{
    Units.Reset();

    for (int32 Index = 0; Index < MaxUnitWidgets; ++Index)
    {
        UROPWidgetFableGaugeItem* Unit = Cast<UROPWidgetFableGaugeItem>(GetWidgetFromName(*FString::Printf(TEXT("%s%d"), *UnitPrefix, Index)));
        if (nullptr == Unit)
        {
            break;
        }

        Units.Add(Unit);
    }
}

void UROPWidgetFableGauge::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelPlayerStatus::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelPlayerStatus>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        return;
    }

    using FDescriptor = UROPViewModelPlayerStatus::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleFableChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Fable, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::MaxFable, Delegate);
}

void UROPWidgetFableGauge::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetFableGauge::HandleFableChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    Refresh();
}

void UROPWidgetFableGauge::Refresh()
{
    const float PointsPerUnit = UROPAttributeSetPlayer::FablePointsPerUnit;
    const float Fable = ViewModel ? ViewModel->GetFable() : 0.f;
    const int32 MaxUnits = ViewModel ? FMath::FloorToInt32(ViewModel->GetMaxFable() / PointsPerUnit) : 0;

    for (int32 Index = 0; Index < Units.Num(); ++Index)
    {
        UROPWidgetFableGaugeItem* Unit = Units[Index];
        if (nullptr == Unit)
        {
            continue;
        }

        if (Index >= MaxUnits)
        {
            Unit->SetVisibility(ESlateVisibility::Collapsed);
            continue;
        }

        Unit->SetVisibility(ESlateVisibility::HitTestInvisible);
        Unit->SetFillRatio((Fable - Index * PointsPerUnit) / PointsPerUnit);
    }
}
