// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetWindow.h"
#include <Engine/World.h>
#include <Animation/WidgetAnimation.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <UI/ViewModel/ROPViewModelWindow.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/Common/ROPWidgetTabEntry.h>
#include <Components/ListView.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPWidgetWindow::UROPWidgetWindow(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetWindow::NativeConstruct()
{
    Super::NativeConstruct();

    /* 빈 곳에서도 마우스를 받아야 한다
      (기본값 SelfHitTestInvisible이면 빈 곳을 누를 때 클릭이 게임 뷰포트로 지나가 키보드 포커스를 빼앗긴다) */
    SetVisibility(ESlateVisibility::Visible);

    /* 기본 탭 = BP Tabs. 실행 중 탭을 쓰는 하위 창은 Super 뒤에 SetRuntimeTabs로 바꾼다 */
    BindTabInputs();
    ActiveTabs = Tabs;
    RebuildTabItems();
    if (ActiveTabs.Num() > 0)
    {
        ApplyTabSelection(0);
    }

    if (Ani_Open)
    {
        PlayAnimation(Ani_Open, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
    }

    /* 방금 뷰포트에 올라간 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
    FocusWindow();
    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusWindow);
    }
}

void UROPWidgetWindow::NativeDestruct()
{
    UnbindViewModel();

    if (List_Tab)
    {
        List_Tab->OnItemClicked().Remove(TabClickedHandle);
    }
    if (Btn_Tab_LeftKey)
    {
        Btn_Tab_LeftKey->OnClicked.RemoveAll(this);
    }
    if (Btn_Tab_RightKey)
    {
        Btn_Tab_RightKey->OnClicked.RemoveAll(this);
    }

    Super::NativeDestruct();
}

FReply UROPWidgetWindow::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 누르고 있어서 반복된 입력으로는 닫지 않는다 (아래 화면에서 누른 키가 이어지는 경우) */
    if (!InKeyEvent.IsRepeat() && (Key == EKeys::Escape || Key == EKeys::BackSpace))
    {
        RequestClose();
    }
    else if (!InKeyEvent.IsRepeat() && (Key == EKeys::Q || Key == EKeys::E))
    {
        RequestTabStep(Key == EKeys::Q ? -1 : 1);
    }

    /* 창이 떠 있는 동안 키 입력은 게임으로 넘기지 않는다 */
    return FReply::Handled();
}

FReply UROPWidgetWindow::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (게임 뷰포트가 포커스를 가져가지 않게) */
    return CharacterRoomView != EROPCharacterRoomView::None ? BeginCharacterDrag(InMouseEvent) : FReply::Handled();
}

void UROPWidgetWindow::SetWindowViewModel(UROPViewModelWindow* InViewModel)
{
    UnbindViewModel();

    ViewModel = InViewModel;
    if (!ViewModel)
    {
        return;
    }

    using FDescriptor = UROPViewModelWindow::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(UROPViewModelUIScreen::FFieldNotificationClassDescriptor::bInputSuspended, Delegate);
}

void UROPWidgetWindow::RequestClose()
{
    if (ViewModel)
    {
        ViewModel->RequestClose();
    }
}

void UROPWidgetWindow::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetWindow::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelWindow::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        /* 창이 닫히면 뷰포트에서 뗀다 (다시 열 때는 HUD가 새로 만든다) */
        if (ViewModel && !ViewModel->GetIsOpen())
        {
            UnbindViewModel();
            RemoveFromParent();
        }
        return;
    }

    const bool bSuspended = ViewModel && ViewModel->GetInputSuspended();
    if (!bSuspended)
    {
        if (bHiddenByTopWindow)
        {
            /* 다시 보인 프레임에는 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
            bHiddenByTopWindow = false;
            SetVisibility(VisibilityBeforeHidden);
            if (const UWorld* World = GetWorld())
            {
                World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusWindow);
            }
        }
        FocusWindow();
    }
    
    OnWindowInputSuspended(bSuspended);
}

void UROPWidgetWindow::FocusWindow()
{
    if (!ViewModel || !ViewModel->GetIsOpen() || ViewModel->GetInputSuspended() || !IsInViewport())
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}

#pragma region [Tabs]
void UROPWidgetWindow::BindTabInputs()
{
    if (List_Tab)
    {
        List_Tab->SetSelectionMode(ESelectionMode::Single);
        List_Tab->OnItemClicked().Remove(TabClickedHandle);
        TabClickedHandle = List_Tab->OnItemClicked().AddUObject(this, &ThisClass::HandleTabClicked);
    }

    if (Btn_Tab_LeftKey)
    {
        Btn_Tab_LeftKey->OnClicked.RemoveAll(this);
        Btn_Tab_LeftKey->OnClicked.AddUObject(this, &ThisClass::HandlePrevTabClicked);
    }
    if (Btn_Tab_RightKey)
    {
        Btn_Tab_RightKey->OnClicked.RemoveAll(this);
        Btn_Tab_RightKey->OnClicked.AddUObject(this, &ThisClass::HandleNextTabClicked);
    }
}

void UROPWidgetWindow::RebuildTabItems()
{
    TabItems.Reset();
    SelectedTabIndex = INDEX_NONE;

    for (int32 TabIndex = 0; TabIndex < ActiveTabs.Num(); ++TabIndex)
    {
        UROPUITabItem* Item = NewObject<UROPUITabItem>(this);
        Item->Label = ActiveTabs[TabIndex].Label;
        Item->Icon = ActiveTabs[TabIndex].Icon;
        Item->TabIndex = TabIndex;
        TabItems.Add(Item);
    }

    if (List_Tab)
    {
        if (TabItems.Num() == 0)
        {
            List_Tab->ClearListItems();
        }
        else
        {
            List_Tab->SetListItems(TabItems);
        }
    }
}

void UROPWidgetWindow::SetRuntimeTabs(const TArray<FROPWindowTab>& InTabs)
{
    ActiveTabs = InTabs;
    RebuildTabItems();
}

void UROPWidgetWindow::SelectTab(int32 Index)
{
    const int32 TabCount = ActiveTabs.Num();
    if (TabCount == 0)
    {
        return;
    }

    /* 끝에서 반대쪽 끝으로 돈다 */
    NativeOnTabRequested(((Index % TabCount) + TabCount) % TabCount);
}

void UROPWidgetWindow::RequestTabStep(int32 Delta)
{
    if (ActiveTabs.Num() == 0)
    {
        return;
    }

    SelectTab(SelectedTabIndex == INDEX_NONE ? 0 : SelectedTabIndex + Delta);
}

void UROPWidgetWindow::NativeOnTabRequested(int32 TabIndex)
{
    ApplyTabSelection(TabIndex);
}

void UROPWidgetWindow::ApplyTabSelection(int32 TabIndex)
{
    SelectedTabIndex = ActiveTabs.IsValidIndex(TabIndex) ? TabIndex : INDEX_NONE;

    /* 고른 탭의 패널만 보인다 (패널 이름이 빈 탭은 패널 전환을 하지 않는다) */
    for (int32 Index = 0; Index < ActiveTabs.Num(); ++Index)
    {
        const FName PanelName = ActiveTabs[Index].PanelName;
        if (PanelName.IsNone())
        {
            continue;
        }

        if (UWidget* Panel = GetWidgetFromName(PanelName))
        {
            Panel->SetVisibility(Index == SelectedTabIndex ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        }
        else
        {
            UE_LOG(LogROPGame, Warning, TEXT("Window[%s] tab panel [%s] not found"), *GetName(), *PanelName.ToString());
        }
    }

    /* 목록 강조 (SetSelectedItem은 OnItemClicked를 부르지 않으므로 요청이 되돌아오지 않는다) */
    if (List_Tab)
    {
        if (TabItems.IsValidIndex(SelectedTabIndex))
        {
            List_Tab->SetSelectedItem(TabItems[SelectedTabIndex]);
        }
        else
        {
            List_Tab->ClearSelection();
        }
    }
}

void UROPWidgetWindow::OpenWindowOnTop(FName InWindowName)
{
    if (!ViewModel)
    {
        return;
    }

    ViewModel->RequestOpenWindow(InWindowName);

    /* 새 창이 열렸으면 이 창의 입력이 멈춰 있다. 열지 못했으면 그대로 둔다 */
    if (ViewModel && ViewModel->GetInputSuspended() && !bHiddenByTopWindow)
    {
        bHiddenByTopWindow = true;
        VisibilityBeforeHidden = GetVisibility();
        SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UROPWidgetWindow::HandleTabClicked(UObject* Item)
{
    if (const UROPUITabItem* TabItem = Cast<UROPUITabItem>(Item))
    {
        SelectTab(TabItem->TabIndex);
    }
}

void UROPWidgetWindow::HandlePrevTabClicked()
{
    RequestTabStep(-1);
}

void UROPWidgetWindow::HandleNextTabClicked()
{
    RequestTabStep(1);
}
#pragma endregion