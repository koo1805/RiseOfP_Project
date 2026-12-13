// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetListMenu.h"
#include <Components/ListView.h>
#include <Components/TextBlock.h>
#include <Components/RichTextBlock.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <Animation/WidgetAnimation.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPWidgetListMenu::UROPWidgetListMenu(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetListMenu::NativeConstruct()
{
    Super::NativeConstruct();

    if (List_Answer)
    {
        List_Answer->SetSelectionMode(ESelectionMode::Single);
        ItemClickedHandle = List_Answer->OnItemClicked().AddUObject(this, &ThisClass::HandleItemClicked);
    }

    BindViewModel();
}

void UROPWidgetListMenu::NativeDestruct()
{
    UnbindViewModel();

    if (List_Answer)
    {
        List_Answer->OnItemClicked().Remove(ItemClickedHandle);
    }
    ItemClickedHandle.Reset();

    Super::NativeDestruct();
}

FReply UROPWidgetListMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 열림 연출 중에는 키를 먹기만 하고 아무것도 하지 않는다 */
    if (!IsInputUnlocked())
    {
        return FReply::Handled();
    }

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

    /* 누르고 있어서 반복된 입력으로는 고르거나 닫지 않는다 (상호작용 키 E를 누른 채 메뉴가 뜨는 경우 등) */
    if (!InKeyEvent.IsRepeat())
    {
        if (Key == EKeys::Enter || Key == EKeys::SpaceBar || Key == EKeys::E)
        {
            ConfirmSelection();
            return FReply::Handled();
        }

        if (Key == EKeys::Escape || Key == EKeys::BackSpace)
        {
            RequestClose();
            return FReply::Handled();
        }
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UROPWidgetListMenu::ConfirmSelection()
{
    if (!ViewModel || !IsInputUnlocked())
    {
        return;
    }

    const TArray<TObjectPtr<UROPUIMenuItem>>& Items = ViewModel->GetItems();
    const int32 SelectedIndex = GetSelectedIndex();
    if (Items.IsValidIndex(SelectedIndex) && Items[SelectedIndex])
    {
        /* 받는 쪽에서 메뉴를 닫으며 항목이 바뀔 수 있으므로 태그를 복사해 넘긴다 */
        const FGameplayTag ActionTag = Items[SelectedIndex]->Entry.ActionTag;
        ViewModel->SelectEntry(ActionTag);
    }
}

void UROPWidgetListMenu::RequestClose()
{
    if (ViewModel && IsInputUnlocked())
    {
        ViewModel->RequestClose();
    }
}

FReply UROPWidgetListMenu::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    /* 항목이 아닌 곳을 눌러도 여기서 처리한 것으로 한다.
       처리하지 않으면 클릭이 게임 뷰포트까지 올라가 뷰포트가 포커스를 가져가고, 그 뒤로 메뉴가 키 입력을 받지 못한다 */
    return FReply::Handled();
}

void UROPWidgetListMenu::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelListMenu::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelListMenu>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("List menu viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ViewModel->AddView();

    using FDescriptor = UROPViewModelListMenu::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bInputSuspended, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::MenuName, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::MenuDescription, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Items, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 닫혀 있으므로 숨긴다) */
    RefreshTexts();
    RefreshItems();
    RefreshOpen();
}

void UROPWidgetListMenu::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetListMenu::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelListMenu::FFieldNotificationClassDescriptor;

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
        RefreshTexts();
    }
}

void UROPWidgetListMenu::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();

    SetVisibility(bIsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    if (bIsOpen)
    {
        const UWorld* OpenWorld = GetWorld();
        OpenedTime = OpenWorld ? OpenWorld->GetRealTimeSeconds() : 0.0;

        /* 다시 열릴 때 지난번 선택이 남지 않게 첫 항목으로 되돌린다 */
        RefreshItems();

        /* 열림 연출 : 처음부터 재생 */
        if (Ani_Open)
        {
            PlayAnimation(Ani_Open, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }

        /* 키 입력을 받도록 포커스를 가져온다 (입력 모드는 HUD가 UI 전용으로 바꿔 둔다).
           방금 Collapsed에서 풀린 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
        FocusMenu();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusMenu);
        }
    }

    else if (Ani_Open)
    {
        /* 닫힐 때는 연출 없이 바로 사라진다 */
        StopAnimation(Ani_Open);
    }

    OnMenuOpenChanged(bIsOpen);
}

void UROPWidgetListMenu::RefreshInputSuspended()
{
    if (!ViewModel || !ViewModel->GetIsOpen())
    {
        return;
    }

    /* 메뉴 위에 다른 화면(이동 화면 등)이 떠 있는 동안은 숨겨 두고, 돌아오면 연출 없이 다시 보이며 포커스를 가져온다 */
    const bool bSuspended = ViewModel->GetInputSuspended();
    SetVisibility(bSuspended ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);

    if (!bSuspended)
    {
        FocusMenu();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusMenu);
        }
    }
}

bool UROPWidgetListMenu::IsInputUnlocked() const
{
    /* 열림 연출이 없으면 잠글 이유가 없다 */
    const UWorld* World = GetWorld();
    if (!Ani_Open || !World)
    {
        return true;
    }

    return (World->GetRealTimeSeconds() - OpenedTime) >= InputLockTime;
}

void UROPWidgetListMenu::FocusMenu()
{
    if (!ViewModel || !ViewModel->GetIsOpen() || ViewModel->GetInputSuspended())
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}

void UROPWidgetListMenu::RefreshTexts()
{
    if (!ViewModel)
    {
        return;
    }

    if (Text_Name)
    {
        Text_Name->SetText(ViewModel->GetMenuName());
    }

    if (URichTextBlock* RichDesc = Cast<URichTextBlock>(Text_Desc))
    {
        RichDesc->SetText(ViewModel->GetMenuDescription());
    }
    else if (UTextBlock* PlainDesc = Cast<UTextBlock>(Text_Desc))
    {
        PlainDesc->SetText(ViewModel->GetMenuDescription());
    }
}

void UROPWidgetListMenu::RefreshItems()
{
    if (!ViewModel || !List_Answer)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUIMenuItem>>& Items = ViewModel->GetItems();
    List_Answer->SetListItems(Items);

    /* 항목이 바뀌면 항상 첫 항목을 선택한다 */
    List_Answer->ClearSelection();
    if (Items.Num() > 0)
    {
        List_Answer->SetSelectedItem(Items[0]);
        List_Answer->ScrollToTop();
    }
}

void UROPWidgetListMenu::MoveSelection(int32 Delta)
{
    if (!ViewModel || !List_Answer)
    {
        return;
    }

    const TArray<TObjectPtr<UROPUIMenuItem>>& Items = ViewModel->GetItems();
    if (Items.Num() == 0)
    {
        return;
    }

    const int32 SelectedIndex = GetSelectedIndex();
    const int32 NewIndex = SelectedIndex == INDEX_NONE
        ? 0
        : (SelectedIndex + Delta + Items.Num()) % Items.Num();

    List_Answer->SetSelectedItem(Items[NewIndex]);
    List_Answer->RequestScrollItemIntoView(Items[NewIndex]);
}

void UROPWidgetListMenu::HandleItemClicked(UObject* Item)
{
    if (List_Answer && Item && IsInputUnlocked())
    {
        List_Answer->SetSelectedItem(Item);
        ConfirmSelection();
    }
}

int32 UROPWidgetListMenu::GetSelectedIndex() const
{
    if (!ViewModel || !List_Answer)
    {
        return INDEX_NONE;
    }

    const UObject* SelectedItem = List_Answer->GetSelectedItem<UObject>();
    return ViewModel->GetItems().IndexOfByPredicate([SelectedItem](const TObjectPtr<UROPUIMenuItem>& Item)
        {
            return Item == SelectedItem;
        });
}
