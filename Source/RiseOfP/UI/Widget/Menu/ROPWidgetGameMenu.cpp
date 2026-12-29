// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGameMenu.h"
#include <Components/PanelWidget.h>
#include <Components/TextBlock.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <Animation/WidgetAnimation.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UObject/UnrealType.h>
#include <UI/ViewModel/ROPViewModelGameMenu.h>
#include <GlobalDefines/ROPLogDefines.h>

#include "GlobalDefines/ROPGameplayTags.h"
#include "UI/ViewModel/ROPViewModelEquipment.h"
#include "UI/ViewModel/ROPViewModelInventoryItem.h"
#include "UI/Widget/Common/ROPWidgetKeyButton.h"
#include "UI/Widget/Inventory/ROPWidgetInventoryItemEntry.h"

UROPWidgetGameMenu::UROPWidgetGameMenu(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
    
    BeltSlotTags.Add(TEXT("Belt1_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_1);
    BeltSlotTags.Add(TEXT("Belt1_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_2);
    BeltSlotTags.Add(TEXT("Belt1_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_3);
    BeltSlotTags.Add(TEXT("Belt2_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_1);
    BeltSlotTags.Add(TEXT("Belt2_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_2);
    BeltSlotTags.Add(TEXT("Belt2_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_3);
}

void UROPWidgetGameMenu::NativeConstruct()
{
    Super::NativeConstruct();

    CollectMenuButtons();
    BindEquipmentViewModel();
    BindViewModel();
}

void UROPWidgetGameMenu::NativeDestruct()
{
    UnbindViewModel();
    UnbindEquipmentViewModel();
    MenuButtons.Reset();

    Super::NativeDestruct();
}

void UROPWidgetGameMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    
    InitBelt();
}

FReply UROPWidgetGameMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 이동은 누르고 있으면 반복한다 */
    if (Key == EKeys::Up || Key == EKeys::W)
    {
        MoveSelection(0, -1);
    }
    else if (Key == EKeys::Down || Key == EKeys::S)
    {
        MoveSelection(0, 1);
    }
    else if (Key == EKeys::Left || Key == EKeys::A)
    {
        MoveSelection(-1, 0);
    }
    else if (Key == EKeys::Right || Key == EKeys::D)
    {
        MoveSelection(1, 0);
    }
    /* 누르고 있어서 반복된 입력으로는 고르거나 닫지 않는다 (메뉴를 연 ESC가 이어지는 경우) */
    else if (!InKeyEvent.IsRepeat())
    {
        if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
        {
            if (SelectedBeltTag.IsValid())
            {
                RequestBeltItemSelect();
            }
            else
            {
                ActivateSelectedButton();
            }
        }
        else if (Key == UnequipKey)
        {
            RequestBeltUnequip();
        }
        else if (Key == EKeys::Escape || Key == EKeys::BackSpace)
        {
            if (ViewModel)
            {
                ViewModel->RequestClose();
            }
        }
    }

    /* 메뉴가 떠 있는 동안 키 입력은 게임으로 넘기지 않는다 */
    return FReply::Handled();
}

FReply UROPWidgetGameMenu::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        const int32 HoveredIndex = FindHoveredButton();
        if (HoveredIndex != INDEX_NONE)
        {
            SelectButton(HoveredIndex);
            ActivateSelectedButton();
        }
    }

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (게임 뷰포트가 포커스를 가져가지 않게) */
    return FReply::Handled();
}

FReply UROPWidgetGameMenu::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    /* 버튼이나 칸 위에 있을 때만 바꾼다 (빈 곳으로 나가면 마지막 선택 유지) */
    const int32 HoveredIndex = FindHoveredButton();
    if (HoveredIndex != INDEX_NONE)
    {
        if (HoveredIndex != SelectedIndex)
        {
            SelectButton(HoveredIndex);
        }
    }
    else
    {
        const FGameplayTag HoveredTag = FindHoveredBeltSlot();
        if (HoveredTag.IsValid() && HoveredTag != SelectedBeltTag)
        {
            SelectBeltSlot(HoveredTag);
        }
    }

    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void UROPWidgetGameMenu::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelGameMenu::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelGameMenu>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Game menu viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ViewModel->AddView();

    using FDescriptor = UROPViewModelGameMenu::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(UROPViewModelUIScreen::FFieldNotificationClassDescriptor::bInputSuspended, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 닫혀 있으므로 숨긴다) */
    RefreshOpen();
}

void UROPWidgetGameMenu::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetGameMenu::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelGameMenu::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        RefreshOpen();
    }
    /* 위에 창(장비·인벤토리 등)이 뜨면 메뉴는 숨고, 그 창이 닫혀 다시 입력을 받게 되면 보이며 포커스를 되찾는다 */
    else if (ViewModel && ViewModel->GetIsOpen())
    {
        const bool bSuspended = ViewModel->GetInputSuspended();
        SetVisibility(bSuspended ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        if (!bSuspended)
        {
            FocusMenu();
        }
    }
}

void UROPWidgetGameMenu::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();

    SetVisibility(bIsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    if (bIsOpen)
    {
        /* 열 때마다 첫 버튼부터 */
        SelectButton(0);

        if (Ani_Visible)
        {
            PlayAnimation(Ani_Visible, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }

        /* 방금 Collapsed에서 풀린 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
        FocusMenu();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusMenu);
        }
    }
    else if (Ani_Visible)
    {
        StopAnimation(Ani_Visible);
    }

    OnMenuOpenChanged(bIsOpen);
}

void UROPWidgetGameMenu::CollectMenuButtons()
{
    MenuButtons.Reset();

    if (!Group_Menu)
    {
        return;
    }

    for (int32 ChildIndex = 0; ChildIndex < Group_Menu->GetChildrenCount(); ++ChildIndex)
    {
        if (UUserWidget* Button = Cast<UUserWidget>(Group_Menu->GetChildAt(ChildIndex)))
        {
            MenuButtons.Add(Button);
        }
    }
}

void UROPWidgetGameMenu::SelectButton(int32 Index)
{
    /* 메뉴 버튼과 벨트 칸은 둘 중 하나만 선택된다 */
    SelectedBeltTag = FGameplayTag();
    RefreshBeltSelection();

    SelectedIndex = MenuButtons.IsEmpty() ? INDEX_NONE : FMath::Clamp(Index, 0, MenuButtons.Num() - 1);
    RefreshButtonSelection();
}

void UROPWidgetGameMenu::ActivateSelectedButton()
{
    if (!ViewModel || !MenuButtons.IsValidIndex(SelectedIndex))
    {
        return;
    }

    ViewModel->RequestWindow(GetButtonName(MenuButtons[SelectedIndex]));
}

int32 UROPWidgetGameMenu::FindHoveredButton() const
{
    for (int32 ButtonIndex = 0; ButtonIndex < MenuButtons.Num(); ++ButtonIndex)
    {
        if (MenuButtons[ButtonIndex] && MenuButtons[ButtonIndex]->IsHovered())
        {
            return ButtonIndex;
        }
    }
    return INDEX_NONE;
}

FGameplayTag UROPWidgetGameMenu::FindHoveredBeltSlot() const
{
    for (const TPair<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>>& Pair : BeltWidgets)
    {
        if (Pair.Value && Pair.Value->IsHovered())
        {
            return Pair.Key;
        }
    }
    return FGameplayTag();
}

FName UROPWidgetGameMenu::GetButtonName(const UUserWidget* Button) const
{
    const FNameProperty* Property = Button ? FindFProperty<FNameProperty>(Button->GetClass(), ButtonWindowNameProperty) : nullptr;
    return Property ? Property->GetPropertyValue_InContainer(Button) : NAME_None;
}

FText UROPWidgetGameMenu::GetButtonText(const UUserWidget* Button, FName PropertyName) const
{
    const FTextProperty* Property = (Button && !PropertyName.IsNone()) ? FindFProperty<FTextProperty>(Button->GetClass(), PropertyName) : nullptr;
    return Property ? Property->GetPropertyValue_InContainer(Button) : FText::GetEmpty();
}

void UROPWidgetGameMenu::FocusMenu()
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

void UROPWidgetGameMenu::InitBelt()
{
    /* 미사용하는 벨트 슬롯은 숨김 처리한다 -> 현재는 하드 코딩 */
    for (const FName& WidgetName : UnusedBeltNames)
    {
        if (UWidget* Widget = GetWidgetFromName(WidgetName))
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    for (const TPair<FName, FGameplayTag>& Pair : BeltSlotTags)
    {
        /* 각 슬롯에 태그 유효성 검사 */
        UROPWidgetInventoryItemEntry* SlotWidget = Cast<UROPWidgetInventoryItemEntry>(GetWidgetFromName(Pair.Key));
        if (!SlotWidget || !Pair.Value.IsValid())
        {
            UE_LOG(LogROPGame, Warning, TEXT("Game menu[%s] belt widget [%s] not found or has no slot tag"), *GetName(), *Pair.Key.ToString());
            continue;
        }

        /* 슬롯 모드 : 장착 표시(Img_Equip)를 숨긴다 */
        SlotWidget->InitAsSlot();
        SlotWidget->OnSlotClicked.AddUObject(this, &ThisClass::HandleBeltSlotClicked, Pair.Value);
        BeltWidgets.Add(Pair.Value, SlotWidget);
    }
    
    /* 벨트 부분의 SubTitle 텍스트 지정 */
    const TPair<FName, FText> SubTitles[] =
    {
        { TEXT("SubTitle_Belt_1"), NSLOCTEXT("ROPGameMenu", "BeltRow1", "상단 벨트") },
        { TEXT("SubTitle_Belt_2"), NSLOCTEXT("ROPGameMenu", "BeltRow2", "하단 벨트") },
    };
    for (const TPair<FName, FText>& Pair : SubTitles)
    {
        const UUserWidget* SubTitle = Cast<UUserWidget>(GetWidgetFromName(Pair.Key));
        if (UTextBlock* Text = SubTitle ? Cast<UTextBlock>(SubTitle->GetWidgetFromName(TEXT("Text_Title"))) : nullptr)
        {
            Text->SetText(Pair.Value);
        }
    }
}

void UROPWidgetGameMenu::BindEquipmentViewModel()
{
    UnbindEquipmentViewModel();

    /* 슬롯에 해당하는 장착품 뷰모델 가져오기 */
    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelEquipment::StaticClass();
        Context.ContextName = EquipmentViewModelName;
        EquipmentViewModel = Cast<UROPViewModelEquipment>(Collection->FindViewModelInstance(Context));
    }

    /* 바인딩 진행, FieldId인 Slots 값이 변화하면 바인딩한 함수 호출 */
    if (EquipmentViewModel)
    {
        EquipmentViewModel->AddFieldValueChangedDelegate(
            UROPViewModelEquipment::FFieldNotificationClassDescriptor::Slots,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleEquipmentFieldChanged));
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("Equipment viewmodel [%s] not found. Game menu[%s] belt shows nothing."), *EquipmentViewModelName.ToString(), *GetName());
    }

    RefreshBelt();
}

void UROPWidgetGameMenu::UnbindEquipmentViewModel()
{
    if (EquipmentViewModel)
    {
        EquipmentViewModel->RemoveAllFieldValueChangedDelegates(this);
        EquipmentViewModel = nullptr;
    }
}

void UROPWidgetGameMenu::HandleEquipmentFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshBelt();
}

void UROPWidgetGameMenu::RefreshBelt()
{
    for (const TPair<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>>& Pair : BeltWidgets)
    {
        const bool bHasSlot = EquipmentViewModel && EquipmentViewModel->HasSlot(Pair.Key);

        /* 호버와 클릭을 받아야 하므로 Visible */
        Pair.Value->SetVisibility(bHasSlot ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        Pair.Value->SetSlotItem(bHasSlot ? EquipmentViewModel->GetSlotItem(Pair.Key) : nullptr);
    }

    /* 없어진 슬롯이면 선택을 푼다 (인벤토리 연결 해제 등) */
    if (!EquipmentViewModel || !EquipmentViewModel->HasSlot(SelectedBeltTag))
    {
        SelectedBeltTag = FGameplayTag();
    }

    /* 장착·해제 결과를 하단 안내에도 반영한다 */
    RefreshBeltSelection();
}

void UROPWidgetGameMenu::RefreshButtonSelection()
{
    for (int32 ButtonIndex = 0; ButtonIndex < MenuButtons.Num(); ++ButtonIndex)
    {
        UUserWidget* Button = MenuButtons[ButtonIndex];
        UWidget* SelectedImage = (Button && !SelectedImageName.IsNone()) ? Button->GetWidgetFromName(SelectedImageName) : nullptr;
        if (SelectedImage)
        {
            SelectedImage->SetVisibility(ButtonIndex == SelectedIndex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }

    /* 선택이 없으면 GetButtonText가 빈 문구를 준다 */
    const UUserWidget* SelectedButton = MenuButtons.IsValidIndex(SelectedIndex) ? MenuButtons[SelectedIndex].Get() : nullptr;
    if (Text_Title)
    {
        Text_Title->SetText(GetButtonText(SelectedButton, ButtonTitleProperty));
    }
    if (Text_Desc)
    {
        Text_Desc->SetText(GetButtonText(SelectedButton, ButtonDescProperty));
    }
}

void UROPWidgetGameMenu::MoveSelection(int32 DeltaX, int32 DeltaY)
{
    const TArray<TArray<FGameplayTag>> BeltRows = BuildBeltRows();

    /* 지금 선택 위치. 0번 줄 = 메뉴 버튼, 1번 줄부터 벨트 */
    int32 Row = 0;
    int32 Column = SelectedIndex;
    if (SelectedBeltTag.IsValid())
    {
        for (int32 RowIndex = 0; RowIndex < BeltRows.Num(); ++RowIndex)
        {
            const int32 Found = BeltRows[RowIndex].IndexOfByKey(SelectedBeltTag);
            if (Found != INDEX_NONE)
            {
                Row = RowIndex + 1;
                Column = Found;
                break;
            }
        }
    }

    /* 선택이 없으면 첫 버튼부터 */
    if (Column == INDEX_NONE)
    {
        SelectButton(0);
        return;
    }

    /* 양 끝에서 멈춘다. 옮긴 줄이 짧으면 그 줄의 마지막 칸 */
    Row = FMath::Clamp(Row + DeltaY, 0, BeltRows.Num());
    Column += DeltaX;

    if (Row == 0)
    {
        /* 버튼 번호 범위는 SelectButton이 맞춘다 */
        SelectButton(Column);
        return;
    }

    const TArray<FGameplayTag>& SlotTags = BeltRows[Row - 1];
    SelectBeltSlot(SlotTags[FMath::Clamp(Column, 0, SlotTags.Num() - 1)]);

}

TArray<TArray<FGameplayTag>> UROPWidgetGameMenu::BuildBeltRows() const
{
    TArray<TArray<FGameplayTag>> Rows;
    if (!EquipmentViewModel)
    {
        return Rows;
    }

    const FGameplayTag RowTags[] =
    {
        ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots,
        ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots,
    };

    for (const FGameplayTag& RowTag : RowTags)
    {
        /* 칸 순서는 장비 ViewModel의 슬롯 순서를 따른다 */
        TArray<FGameplayTag> Row;
        for (const FROPEquipmentSlotInfo& Info : EquipmentViewModel->GetSlots())
        {
            if (Info.SlotTag.MatchesTag(RowTag) && BeltWidgets.Contains(Info.SlotTag))
            {
                Row.Add(Info.SlotTag);
            }
        }

        if (!Row.IsEmpty())
        {
            Rows.Add(MoveTemp(Row));
        }
    }
    return Rows;
}

void UROPWidgetGameMenu::SelectBeltSlot(const FGameplayTag& SlotTag)
{
    SelectedIndex = INDEX_NONE;
    RefreshButtonSelection();

    SelectedBeltTag = SlotTag;
    RefreshBeltSelection();
}

void UROPWidgetGameMenu::HandleBeltSlotClicked(FGameplayTag SlotTag)
{
    SelectBeltSlot(SlotTag);
    RequestBeltItemSelect();
}

void UROPWidgetGameMenu::RefreshBeltSelection()
{
    const bool bHasSelection = SelectedBeltTag.IsValid();
    for (const TPair<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>>& Pair : BeltWidgets)
    {
        Pair.Value->SetSlotSelected(bHasSelection && Pair.Key == SelectedBeltTag);
    }

    if (Item_Info)
    {
        Item_Info->SetVisibility(bHasSelection ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    const UROPViewModelInventoryItem* Item = (bHasSelection && EquipmentViewModel) ? EquipmentViewModel->GetSlotItem(SelectedBeltTag) : nullptr;
    if (Text_ItemName)
    {
        Text_ItemName->SetText(Item ? Item->GetItemName() : NSLOCTEXT("ROPGameMenu", "EmptySlot", "빈 슬롯"));
    }

    /* 원작 BP 기본값이 Hidden이라 직접 켠다 */
    if (Btn_Change)
    {
        Btn_Change->SetKeyButton(TEXT("SpaceBar"), Item
            ? NSLOCTEXT("ROPGameMenu", "Change", "변경")
            : NSLOCTEXT("ROPGameMenu", "Equip", "장착"));
        Btn_Change->SetVisibility(ESlateVisibility::HitTestInvisible);
    }
    if (Btn_Unequip)
    {
        Btn_Unequip->SetKeyButton(TEXT("R"), NSLOCTEXT("ROPGameMenu", "Unequip", "해제"));
        Btn_Unequip->SetVisibility(Item ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetGameMenu::RequestBeltItemSelect()
{
    if (!ViewModel || !EquipmentViewModel || !SelectedBeltTag.IsValid())
    {
        return;
    }

    /* 장비 창은 열릴 때 이 상태를 보고 목록부터 보인다 */
    EquipmentViewModel->SelectSlot(SelectedBeltTag);
    EquipmentViewModel->BeginSelectItem();
    ViewModel->RequestWindow(EquipmentWindowName);

    /* 창이 뜨면 메뉴 입력이 멈춘다. 뜨지 않았으면 되돌린다 */
    if (!ViewModel->GetInputSuspended())
    {
        EquipmentViewModel->EndSelectItem();
    }
}

void UROPWidgetGameMenu::RequestBeltUnequip()
{
    /* 고른 칸이 없거나 빈 칸이면 해제할 것이 없다 */
    if (!EquipmentViewModel || !SelectedBeltTag.IsValid() || !EquipmentViewModel->GetSlotItem(SelectedBeltTag))
    {
        return;
    }

    EquipmentViewModel->SelectSlot(SelectedBeltTag);
    EquipmentViewModel->RequestUnequipSelectedSlot();
}