// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetConfirmPopup.h"
#include <Components/RichTextBlock.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <Animation/WidgetAnimation.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelConfirmPopup.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPWidgetConfirmPopup::UROPWidgetConfirmPopup(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetConfirmPopup::NativeConstruct()
{
    Super::NativeConstruct();

    /* 키 안내 버튼을 마우스로 눌러도 같은 동작을 한다 */
    if (Btn_Confirm)
    {
        Btn_Confirm->OnClicked.AddUObject(this, &ThisClass::Confirm);
    }
    if (Btn_Cancel)
    {
        Btn_Cancel->OnClicked.AddUObject(this, &ThisClass::Cancel);
    }

    BindViewModel();
}

void UROPWidgetConfirmPopup::NativeDestruct()
{
    UnbindViewModel();

    if (Btn_Confirm)
    {
        Btn_Confirm->OnClicked.RemoveAll(this);
    }
    if (Btn_Cancel)
    {
        Btn_Cancel->OnClicked.RemoveAll(this);
    }

    Super::NativeDestruct();
}

FReply UROPWidgetConfirmPopup::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 누르고 있어서 반복된 입력으로는 고르지 않는다 (아래 화면에서 누른 키가 이어지는 경우) */
    if (!InKeyEvent.IsRepeat())
    {
        if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
        {
            Confirm();
        }
        else if (Key == EKeys::Escape || Key == EKeys::BackSpace)
        {
            Cancel();
        }
    }

    /* 팝업이 떠 있는 동안 키 입력은 아래 화면으로 넘기지 않는다 */
    return FReply::Handled();
}

FReply UROPWidgetConfirmPopup::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (아래 화면이나 게임 뷰포트로 넘어가지 않게) */
    return FReply::Handled();
}

void UROPWidgetConfirmPopup::Confirm()
{
    if (ViewModel)
    {
        ViewModel->Confirm();
    }
}

void UROPWidgetConfirmPopup::Cancel()
{
    if (ViewModel)
    {
        ViewModel->Cancel();
    }
}

void UROPWidgetConfirmPopup::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelConfirmPopup::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelConfirmPopup>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Confirm popup viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ViewModel->AddView();

    using FDescriptor = UROPViewModelConfirmPopup::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Title, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Message, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Buttons, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 닫혀 있으므로 숨긴다) */
    RefreshTexts();
    RefreshButtons();
    RefreshOpen();
}

void UROPWidgetConfirmPopup::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetConfirmPopup::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelConfirmPopup::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        RefreshOpen();
    }
    else if (FieldId == FDescriptor::Buttons)
    {
        RefreshButtons();
    }
    else
    {
        RefreshTexts();
    }
}

void UROPWidgetConfirmPopup::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();

    SetVisibility(bIsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    if (bIsOpen)
    {
        if (Ani_Open)
        {
            PlayAnimation(Ani_Open, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }

        /* 방금 Collapsed에서 풀린 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
        FocusPopup();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusPopup);
        }
    }
    else if (Ani_Open)
    {
        StopAnimation(Ani_Open);
    }

    OnPopupOpenChanged(bIsOpen);
}

void UROPWidgetConfirmPopup::RefreshTexts()
{
    if (!ViewModel)
    {
        return;
    }

    SetModuleText(Module_Title, TitleTextName, TitleFormat, ViewModel->GetTitle());
    SetModuleText(Module_Info, InfoTextName, InfoFormat, ViewModel->GetMessage());
}

void UROPWidgetConfirmPopup::SetModuleText(UUserWidget* Module, FName TextWidgetName, const FText& Format, const FText& Text)
{
    URichTextBlock* TextBlock = (Module && !TextWidgetName.IsNone()) ? Cast<URichTextBlock>(Module->GetWidgetFromName(TextWidgetName)) : nullptr;
    if (!TextBlock)
    {
        return;
    }

    /* 리치 텍스트의 스타일 태그는 줄을 넘지 못한다 (넘으면 태그가 글자 그대로 보인다) → 줄마다 따로 씌운다 */
    TArray<FString> Lines;
    Text.ToString().ParseIntoArrayLines(Lines, false);

    TArray<FText> StyledLines;
    for (const FString& Line : Lines)
    {
        StyledLines.Add(Line.IsEmpty() ? FText::GetEmpty() : FText::Format(Format, FText::FromString(Line)));
    }

    TextBlock->SetText(FText::Join(FText::FromString(TEXT("\n")), StyledLines));
}

void UROPWidgetConfirmPopup::FocusPopup()
{
    if (!ViewModel || !ViewModel->GetIsOpen())
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}

void UROPWidgetConfirmPopup::RefreshButtons()
{
    const EROPPopupButtons Buttons = ViewModel ? ViewModel->GetButtons() : EROPPopupButtons::ConfirmCancel;

    if (Btn_Confirm)
    {
        Btn_Confirm->SetVisibility(Buttons == EROPPopupButtons::None ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
    }
    if (Btn_Cancel)
    {
        Btn_Cancel->SetVisibility(Buttons == EROPPopupButtons::ConfirmCancel ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
    if (Busy)
    {
        Busy->SetVisibility(Buttons == EROPPopupButtons::None ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
