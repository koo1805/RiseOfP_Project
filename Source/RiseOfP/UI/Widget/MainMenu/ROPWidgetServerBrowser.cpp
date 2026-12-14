// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetServerBrowser.h"
#include <Components/ListView.h>
#include <Components/TextBlock.h>
#include <Animation/WidgetAnimation.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/MainMenu/ROPViewModelServerBrowser.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPWidgetServerBrowser::UROPWidgetServerBrowser(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetServerBrowser::NativeConstruct()
{
    Super::NativeConstruct();

    if (List_Server)
    {
        List_Server->SetSelectionMode(ESelectionMode::Single);
        ItemClickedHandle = List_Server->OnItemClicked().AddUObject(this, &ThisClass::HandleItemClicked);
    }

    /* 키 안내 버튼을 마우스로 눌러도 같은 동작을 한다 */
    if (Btn_Join)
    {
        Btn_Join->OnClicked.AddUObject(this, &ThisClass::JoinSelected);
    }
    if (Btn_Refresh)
    {
        Btn_Refresh->OnClicked.AddUObject(this, &ThisClass::Refresh);
    }
    if (Btn_Quit)
    {
        Btn_Quit->OnClicked.AddUObject(this, &ThisClass::Quit);
    }

    if (Ani_Close)
    {
        FWidgetAnimationDynamicEvent CloseFinished;
        CloseFinished.BindDynamic(this, &ThisClass::HandleCloseAnimationFinished);
        BindToAnimationFinished(Ani_Close, CloseFinished);
    }

    BindViewModel();
}

void UROPWidgetServerBrowser::NativeDestruct()
{
    UnbindViewModel();

    if (List_Server)
    {
        List_Server->OnItemClicked().Remove(ItemClickedHandle);
    }
    ItemClickedHandle.Reset();

    for (UROPWidgetKeyButton* Button : { Btn_Join.Get(), Btn_Refresh.Get(), Btn_Quit.Get() })
    {
        if (Button)
        {
            Button->OnClicked.RemoveAll(this);
        }
    }

    Super::NativeDestruct();
}

FReply UROPWidgetServerBrowser::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    if (!CanReceiveInput())
    {
        return FReply::Handled();
    }

    const FKey Key = InKeyEvent.GetKey();

    if (Key == EKeys::Up || Key == EKeys::W)
    {
        MoveSelection(-1);
        return FReply::Handled();
    }

    if (Key == EKeys::Down || Key == EKeys::S)
    {
        MoveSelection(1);
        return FReply::Handled();
    }

    /* 누르고 있어서 반복된 입력으로는 고르지 않는다 (팝업을 닫은 키가 이어지는 경우 등) */
    if (!InKeyEvent.IsRepeat())
    {
        if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
        {
            JoinSelected();
            return FReply::Handled();
        }

        if (Key == EKeys::R || Key == EKeys::F5)
        {
            Refresh();
            return FReply::Handled();
        }

        if (Key == EKeys::Escape)
        {
            Quit();
            return FReply::Handled();
        }
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UROPWidgetServerBrowser::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (게임 뷰포트가 포커스를 가져가지 않게) */
    FocusBrowser();
    return FReply::Handled();
}

void UROPWidgetServerBrowser::JoinSelected()
{
    if (!ViewModel || !CanReceiveInput())
    {
        return;
    }

    const TArray<TObjectPtr<UROPUIServerItem>>& Items = ViewModel->GetItems();
    const int32 SelectedIndex = GetSelectedIndex();
    if (Items.IsValidIndex(SelectedIndex) && Items[SelectedIndex])
    {
        ViewModel->RequestJoin(Items[SelectedIndex]->Session.ResultIndex);
    }
}

void UROPWidgetServerBrowser::Refresh()
{
    if (ViewModel && CanReceiveInput())
    {
        ViewModel->RequestRefresh();
    }
}

void UROPWidgetServerBrowser::Quit()
{
    if (ViewModel && CanReceiveInput())
    {
        ViewModel->RequestQuit();
    }
}

void UROPWidgetServerBrowser::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelServerBrowser::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelServerBrowser>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Server browser viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    using FDescriptor = UROPViewModelServerBrowser::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bInputSuspended, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Items, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::StatusText, Delegate);

    /* 지금 값으로 맞춘다 (처음에는 닫힘 연출 없이 숨긴 상태에서 시작) */
    SetVisibility(ESlateVisibility::Collapsed);
    RefreshItems();
    RefreshStatus();
    RefreshOpen();
}

void UROPWidgetServerBrowser::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetServerBrowser::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelServerBrowser::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        RefreshOpen();
    }
    else if (FieldId == FDescriptor::bInputSuspended)
    {
        RefreshInputSuspended();
    }
    else if (FieldId == FDescriptor::Items)
    {
        RefreshItems();
    }
    else
    {
        RefreshStatus();
    }
}

void UROPWidgetServerBrowser::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();

    if (bIsOpen)
    {
        SetVisibility(ESlateVisibility::Visible);

        if (Ani_Close)
        {
            StopAnimation(Ani_Close);
        }
        if (Ani_Open)
        {
            PlayAnimation(Ani_Open);
        }

        /* 방금 Collapsed에서 풀린 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
        FocusBrowser();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusBrowser);
        }
    }
    else
    {
        if (Ani_Open)
        {
            StopAnimation(Ani_Open);
        }

        /* 처음 만들 때(아직 한 번도 안 보였음)나 닫힘 연출이 없으면 바로 숨긴다 */
        if (Ani_Close && GetVisibility() != ESlateVisibility::Collapsed)
        {
            SetVisibility(ESlateVisibility::HitTestInvisible);
            PlayAnimation(Ani_Close);
        }
        else
        {
            SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UROPWidgetServerBrowser::HandleCloseAnimationFinished()
{
    if (!ViewModel || !ViewModel->GetIsOpen())
    {
        SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UROPWidgetServerBrowser::RefreshItems()
{
    if (!ViewModel || !List_Server)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUIServerItem>>& Items = ViewModel->GetItems();
    List_Server->SetListItems(Items);

    /* 목록이 바뀌면 첫 서버를 선택한다 */
    List_Server->ClearSelection();
    if (Items.Num() > 0)
    {
        List_Server->SetSelectedItem(Items[0]);
        List_Server->ScrollToTop();
    }

    if (Btn_Join)
    {
        Btn_Join->SetVisibility(Items.Num() > 0 ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetServerBrowser::RefreshStatus()
{
    if (!ViewModel || !Text_Status)
    {
        return;
    }

    const FText& StatusText = ViewModel->GetStatusText();
    Text_Status->SetText(StatusText);
    Text_Status->SetVisibility(StatusText.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UROPWidgetServerBrowser::RefreshInputSuspended()
{
    /* 팝업이 닫혀 돌아오면 포커스를 다시 가져온다 (팝업이 떠 있는 동안은 보이는 채로 둔다) */
    if (CanReceiveInput())
    {
        FocusBrowser();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusBrowser);
        }
    }
}

void UROPWidgetServerBrowser::FocusBrowser()
{
    if (!CanReceiveInput())
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}

bool UROPWidgetServerBrowser::CanReceiveInput() const
{
    return ViewModel && ViewModel->GetIsOpen() && !ViewModel->GetInputSuspended();
}

void UROPWidgetServerBrowser::MoveSelection(int32 Delta)
{
    if (!ViewModel || !List_Server)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUIServerItem>>& Items = ViewModel->GetItems();
    if (Items.Num() == 0)
    {
        return;
    }

    const int32 SelectedIndex = GetSelectedIndex();
    const int32 NewIndex = SelectedIndex == INDEX_NONE
        ? 0
        : (SelectedIndex + Delta + Items.Num()) % Items.Num();

    List_Server->SetSelectedItem(Items[NewIndex]);
    List_Server->RequestScrollItemIntoView(Items[NewIndex]);
}

void UROPWidgetServerBrowser::HandleItemClicked(UObject* Item)
{
    if (List_Server && Item && CanReceiveInput())
    {
        List_Server->SetSelectedItem(Item);
        JoinSelected();
    }
}

int32 UROPWidgetServerBrowser::GetSelectedIndex() const
{
    if (!ViewModel || !List_Server)
    {
        return INDEX_NONE;
    }

    const UObject* SelectedItem = List_Server->GetSelectedItem<UObject>();
    return ViewModel->GetItems().IndexOfByPredicate([SelectedItem](const TObjectPtr<UROPUIServerItem>& Item)
        {
            return Item == SelectedItem;
        });
}
