// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetMonologue.h"
#include <Components/RichTextBlock.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelMonologue.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPWidgetMonologue)

void UROPWidgetMonologue::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetMonologue::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

void UROPWidgetMonologue::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelMonologue::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelMonologue>(Collection->FindViewModelInstance(Context));
    }

    if (ViewModel)
    {
        ViewModel->AddFieldValueChangedDelegate(UROPViewModelMonologue::FFieldNotificationClassDescriptor::Text,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged));
        ViewModel->AddFieldValueChangedDelegate(UROPViewModelMonologue::FFieldNotificationClassDescriptor::bVisible,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged));
    }

    Refresh();
}

void UROPWidgetMonologue::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetMonologue::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    Refresh();
}

void UROPWidgetMonologue::Refresh()
{
    const bool bVisible = ViewModel && ViewModel->GetVisible();

    if (Text && ViewModel)
    {
        Text->SetText(ViewModel->GetText());
    }
    if (Group_Text)
    {
        Group_Text->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
