// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetInventory.h"
#include <Blueprint/WidgetTree.h>
#include <Components/ScrollBox.h>
#include <Components/ScrollBoxSlot.h>
#include <Components/SizeBox.h>
#include <Components/TextBlock.h>
#include <Components/TileView.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelInventorySection.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/Common/ROPWidgetContextMenu.h>
#include <UI/Widget/Inventory/ROPWidgetItemInfo.h>
#include <GlobalDefines/ROPLogDefines.h>

#include "ROPWidgetInventoryCounter.h"
#include "GlobalDefines/ROPGameplayTags.h"
#include "UI/ViewModel/ROPViewModelEquipment.h"

namespace ROPInventoryWidget
{
    static void SetShown(UWidget* Widget, bool bShown, ESlateVisibility ShownVisibility = ESlateVisibility::SelfHitTestInvisible)
    {
        if (Widget)
        {
            Widget->SetVisibility(bShown ? ShownVisibility : ESlateVisibility::Collapsed);
        }
    }
    
}

UROPWidgetInventory::UROPWidgetInventory(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 복원한 UIW_Inventory의 이름 규칙 */
    ListGroupNames.Add(EROPInventoryEntryType::Small, FROPInventoryListGroupNames(TEXT("ListSmall_Group"), TEXT("SmallList_SubTitle_"), TEXT("List_Small_")));
    ListGroupNames.Add(EROPInventoryEntryType::Large, FROPInventoryListGroupNames(TEXT("ListLarge_Group"), TEXT("LargeList_SubTitle_"), TEXT("List_Large_")));
    ListGroupNames.Add(EROPInventoryEntryType::Weapon, FROPInventoryListGroupNames(TEXT("ListWeapon_Group"), TEXT("WeaponList_SubTitle_"), TEXT("List_Weapon_")));
    
    /* 장비 창에 탭이 늘면 여기에 추가한다 */
    EquipStartSlots.Add(ROPGameplayTags::Item_EquipmentSlots_Weapons, ROPGameplayTags::Item_EquipmentSlots_Weapons_1);
    EquipStartSlots.Add(ROPGameplayTags::Item_EquipmentSlots_QuickSlots, ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_1);
    EquipStartSlots.Add(ROPGameplayTags::Item_EquipmentSlots_Costume_Head, ROPGameplayTags::Item_EquipmentSlots_Costume_Head_1);
    EquipStartSlots.Add(ROPGameplayTags::Item_EquipmentSlots_Costume_Eyewear, ROPGameplayTags::Item_EquipmentSlots_Costume_Eyewear_1);
    EquipStartSlots.Add(ROPGameplayTags::Item_EquipmentSlots_Costume_Body, ROPGameplayTags::Item_EquipmentSlots_Costume_Body_1);
}

void UROPWidgetInventory::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    InitListGroups();

    if (Btn_ItemInfo)
    {
        Btn_ItemInfo->OnClicked.AddUObject(this, &ThisClass::HandleItemInfoClicked);
    }
    if (Btn_Back)
    {
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::HandleBackClicked);
    }
    if (Btn_Select)
    {
        Btn_Select->SetKeyButton(TEXT("SpaceBar"), NSLOCTEXT("ROPInventory", "Select", "선택"));
        Btn_Select->OnClicked.AddUObject(this, &ThisClass::OpenItemMenu);
    }
    if (ItemMenu)
    {
        ItemMenu->OnConfirmed.AddUObject(this, &ThisClass::HandleItemMenuConfirmed);
    }
}

void UROPWidgetInventory::NativeConstruct()
{
    /* 기반 : BP Tabs(비어 있음)로 탭 목록, 열림 연출, 포커스 */
    Super::NativeConstruct();

    BindInventoryViewModel();
}

void UROPWidgetInventory::NativeDestruct()
{
    UnbindInventoryViewModel();

    Super::NativeDestruct();
}

FReply UROPWidgetInventory::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();
    
    /* 메뉴가 열려 있으면 모든 키를 메뉴가 받는다 (Esc도 창이 아니라 메뉴만 닫는다) */
    if (ItemMenu && ItemMenu->IsMenuOpen())
    {
        ItemMenu->HandleMenuKey(InKeyEvent);
        return FReply::Handled();
    }

    if ((Key == EKeys::SpaceBar || Key == EKeys::Enter) && !InKeyEvent.IsRepeat())
    {
        OpenItemMenu();
        return FReply::Handled();
    }

    /* 칸 이동은 누르고 있으면 반복한다 */
    if (Key == EKeys::Up || Key == EKeys::W)
    {
        MoveSelection(0, -1);
        return FReply::Handled();
    }
    if (Key == EKeys::Down || Key == EKeys::S)
    {
        MoveSelection(0, 1);
        return FReply::Handled();
    }
    if (Key == EKeys::Left || Key == EKeys::A)
    {
        MoveSelection(-1, 0);
        return FReply::Handled();
    }
    if (Key == EKeys::Right || Key == EKeys::D)
    {
        MoveSelection(1, 0);
        return FReply::Handled();
    }
    if (Key == ItemInfoPageKey && !InKeyEvent.IsRepeat())
    {
        HandleItemInfoClicked();
        return FReply::Handled();
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UROPWidgetInventory::NativeOnTabRequested(int32 TabIndex)
{
    /* 선택 상태의 기준은 ViewModel. 반영은 SelectedTabIndex 알림에서 한다 (같은 탭이면 ViewModel이 무시) */
    if (InventoryViewModel)
    {
        InventoryViewModel->SelectTab(TabIndex);
        return;
    }

    Super::NativeOnTabRequested(TabIndex);
}

#pragma region [ViewModel]
void UROPWidgetInventory::BindInventoryViewModel()
{
    UnbindInventoryViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelInventory::StaticClass();
        Context.ContextName = InventoryViewModelName;
        InventoryViewModel = Cast<UROPViewModelInventory>(Collection->FindViewModelInstance(Context));
    }

    if (!InventoryViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Inventory viewmodel [%s] not found. Widget[%s] shows nothing."), *InventoryViewModelName.ToString(), *GetName());
    }
    else
    {
        /* 0 → 1이면 ViewModel이 첫 탭, 첫 아이템으로 초기화한다. 그 알림은 받지 않고 아래에서 한 번에 맞춘다 */
        InventoryViewModel->AddView();

        using FDescriptor = UROPViewModelInventory::FFieldNotificationClassDescriptor;
        const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleInventoryFieldChanged);
        InventoryViewModel->AddFieldValueChangedDelegate(FDescriptor::Tabs, Delegate);
        InventoryViewModel->AddFieldValueChangedDelegate(FDescriptor::SelectedTabIndex, Delegate);
        InventoryViewModel->AddFieldValueChangedDelegate(FDescriptor::Sections, Delegate);
        InventoryViewModel->AddFieldValueChangedDelegate(FDescriptor::SelectedItem, Delegate);
        InventoryViewModel->AddFieldValueChangedDelegate(FDescriptor::IsEmpty, Delegate);
        InventoryViewModel->AddFieldValueChangedDelegate(FDescriptor::ShouldShowQuantityCounter, Delegate);
    }

    /* 지난번에 연 탭 번호가 그대로면 AddView가 알리지 않으므로, 알림에 기대지 않고 전부 맞춘다 */
    RefreshTabs();
    RefreshSections();
    RefreshSelectedItem();
    RefreshEmpty();
}

void UROPWidgetInventory::UnbindInventoryViewModel()
{
    ClearAllSlots();

    if (ItemInfo)
    {
        ItemInfo->SetItem(nullptr, FText::GetEmpty());
    }
    
    /* 카운터가 마지막 선택 아이템의 구독을 쥐고 있지 않게 푼다 */
    if (HasItem_Counter)
    {
        HasItem_Counter->SetItem(nullptr);
    }

    if (InventoryViewModel)
    {
        InventoryViewModel->RemoveAllFieldValueChangedDelegates(this);
        InventoryViewModel->RemoveView();
        InventoryViewModel = nullptr;
    }
}

void UROPWidgetInventory::HandleInventoryFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelInventory::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::Tabs)
    {
        RefreshTabs();
    }
    else if (FieldId == FDescriptor::SelectedTabIndex)
    {
        RefreshSelectedTab();
    }
    else if (FieldId == FDescriptor::Sections)
    {
        /* 칸이 새로 채워졌으므로 선택도 다시 맞춘다 (같은 아이템을 유지하면 SelectedItem 알림이 오지 않는다) */
        RefreshSections();
        RefreshSelectedItem();
    }
    else if (FieldId == FDescriptor::SelectedItem)
    {
        RefreshSelectedItem();
    }
    else if (FieldId == FDescriptor::IsEmpty)
    {
        RefreshEmpty();
    }
    else if (FieldId == FDescriptor::ShouldShowQuantityCounter)
    {
        RefreshCounterVisibility();
    }
}

void UROPWidgetInventory::HandleSectionFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    /* 같은 섹션 안에서 아이템이 추가·삭제·정렬됨 : 그 칸만 다시 채운다 */
    FROPInventoryListGroup* Group = GetActiveGroup();
    if (!Group)
    {
        return;
    }

    for (FROPInventoryListSlot& ListSlot : Group->Slots)
    {
        if (ListSlot.Section == Object)
        {
            FillSlot(ListSlot);
            break;
        }
    }

    RefreshSelectedItem();
}
#pragma endregion

#pragma region [Refresh]
void UROPWidgetInventory::RefreshTabs()
{
    TArray<FROPWindowTab> RuntimeTabs;
    if (InventoryViewModel)
    {
        for (const FROPInventoryTabInfo& TabInfo : InventoryViewModel->GetTabs())
        {
            /* PanelName 없음 : 탭마다 패널을 두지 않고 목록을 다시 채운다 */
            FROPWindowTab& Tab = RuntimeTabs.AddDefaulted_GetRef();
            Tab.Label = TabInfo.Label;
            Tab.Icon = TabInfo.Icon;
        }
    }

    SetRuntimeTabs(RuntimeTabs);
    RefreshSelectedTab();
}

void UROPWidgetInventory::RefreshSelectedTab()
{
    ApplyTabSelection(InventoryViewModel ? InventoryViewModel->GetSelectedTabIndex() : INDEX_NONE);

    /* 탭을 바꾸면 목록 처음부터 */
    if (FROPInventoryListGroup* Group = GetActiveGroup())
    {
        if (Group->Group)
        {
            Group->Group->ScrollToStart();
        }
    }
}

void UROPWidgetInventory::RefreshSections()
{
    ClearAllSlots();

    if (!InventoryViewModel)
    {
        return;
    }

    const TArray<TObjectPtr<UROPViewModelInventorySection>>& Sections = InventoryViewModel->GetSections();
    if (Sections.IsEmpty() || !Sections[0])
    {
        return;
    }

    /* 탭 안의 섹션은 같은 칸 종류를 쓴다 (레이아웃 에셋 규칙). 첫 섹션의 종류로 그룹을 고른다 */
    const EROPInventoryEntryType EntryType = Sections[0]->GetEntryType();
    FROPInventoryListGroup* Group = ListGroups.Find(EntryType);
    if (!Group || !Group->Group)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Inventory[%s] has no list group for entry type %d"), *GetName(), static_cast<int32>(EntryType));
        return;
    }

    ActiveEntryType = EntryType;
    bHasActiveGroup = true;
    /* 휠 스크롤을 받아야 하므로 Visible */
    ROPInventoryWidget::SetShown(Group->Group, true, ESlateVisibility::Visible);

    using FSectionDescriptor = UROPViewModelInventorySection::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleSectionFieldChanged);

    int32 SlotIndex = 0;
    for (UROPViewModelInventorySection* Section : Sections)
    {
        if (!Section)
        {
            continue;
        }
        if (Section->GetEntryType() != EntryType)
        {
            UE_LOG(LogROPGame, Warning, TEXT("Inventory[%s] section [%s] entry type differs from the tab. Skipped."), *GetName(), *Section->GetTitle().ToString());
            continue;
        }
        if (!Group->Slots.IsValidIndex(SlotIndex))
        {
            UE_LOG(LogROPGame, Warning, TEXT("Inventory[%s] has only %d lists for entry type %d. Remaining sections are skipped."),
                *GetName(), Group->Slots.Num(), static_cast<int32>(EntryType));
            break;
        }

        FROPInventoryListSlot& ListSlot = Group->Slots[SlotIndex++];
        ListSlot.Section = Section;
        Section->AddFieldValueChangedDelegate(FSectionDescriptor::Items, Delegate);
        FillSlot(ListSlot);
    }
}

void UROPWidgetInventory::RefreshSelectedItem()
{
    /* 선택이나 목록이 바뀌면 열려 있던 메뉴는 맞지 않는다 */
    if (ItemMenu)
    {
        ItemMenu->CloseMenu();
    }
    
    UROPViewModelInventoryItem* SelectedItem = InventoryViewModel ? InventoryViewModel->GetSelectedItem() : nullptr;

    FROPInventoryListGroup* Group = GetActiveGroup();
    const FROPInventoryListSlot* OwnerSlot = nullptr;

    if (Group)
    {
        for (const FROPInventoryListSlot& ListSlot : Group->Slots)
        {
            if (!ListSlot.List || !ListSlot.Section)
            {
                continue;
            }

            if (SelectedItem && ListSlot.Section->GetItems().Contains(SelectedItem))
            {
                ListSlot.List->SetSelectedItem(SelectedItem);
                OwnerSlot = &ListSlot;
            }
            else
            {
                ListSlot.List->ClearSelection();
            }
        }
    }

    /* 고른 칸이 보이게 스크롤한다 (칸 위젯이 아직 없으면 그 목록 기준) */
    if (Group && Group->Group && OwnerSlot)
    {
        UWidget* EntryWidget = OwnerSlot->List->GetEntryWidgetFromItem(SelectedItem);
        UWidget* ScrollTarget = EntryWidget ? EntryWidget
            : (OwnerSlot->SizeBox ? static_cast<UWidget*>(OwnerSlot->SizeBox.Get()) : static_cast<UWidget*>(OwnerSlot->List.Get()));
        Group->Group->ScrollWidgetIntoView(ScrollTarget, false, EDescendantScrollDestination::IntoView);
    }

    if (ItemInfo)
    {
        ItemInfo->SetItem(SelectedItem, OwnerSlot ? OwnerSlot->Section->GetTitle() : FText::GetEmpty());

        /* BP 기본값이 Collapsed : 고른 아이템이 있을 때만 보인다 */
        ROPInventoryWidget::SetShown(ItemInfo, SelectedItem != nullptr);
    }
    
    if (HasItem_Counter)
    {
        HasItem_Counter->SetItem(InventoryViewModel ? InventoryViewModel->GetSelectedItem() : nullptr);
    }

    RefreshCounterVisibility();
    RefreshItemInfoButton();
    RefreshSelectButton();
}

void UROPWidgetInventory::RefreshEmpty()
{
    const bool bEmpty = !InventoryViewModel || InventoryViewModel->IsEmpty();
    ROPInventoryWidget::SetShown(UIW_NoContents, bEmpty);
}

void UROPWidgetInventory::RefreshCounterVisibility()
{
    const bool bShow = InventoryViewModel && InventoryViewModel->ShouldShowQuantityCounter();
    ROPInventoryWidget::SetShown(HasItem_Counter, bShow);
}

void UROPWidgetInventory::RefreshItemInfoButton()
{
    /* 넘길 페이지가 있을 때만 (무기 : 능력치 → 설명) */
    const bool bShow = ItemInfo && ItemInfo->GetPageCount() > 1;
    ROPInventoryWidget::SetShown(Btn_ItemInfo, bShow, ESlateVisibility::Visible);
}
#pragma endregion

#pragma region [List]
void UROPWidgetInventory::InitListGroups()
{
    ListGroups.Reset();

    for (const TPair<EROPInventoryEntryType, FROPInventoryListGroupNames>& Pair : ListGroupNames)
    {
        FROPInventoryListGroup& Group = ListGroups.Add(Pair.Key);
        Group.Group = Cast<UScrollBox>(GetWidgetFromName(Pair.Value.GroupName));

        for (int32 Number = 1; ; ++Number)
        {
            UTileView* List = Cast<UTileView>(GetWidgetFromName(*FString::Printf(TEXT("%s%d"), *Pair.Value.ListPrefix, Number)));
            if (!List)
            {
                break;
            }

            FROPInventoryListSlot& ListSlot = Group.Slots.AddDefaulted_GetRef();
            ListSlot.List = List;
            ListSlot.SubTitle = GetWidgetFromName(*FString::Printf(TEXT("%s%d"), *Pair.Value.SubTitlePrefix, Number));
            ListSlot.SizeBox = WrapInSizeBox(List);

            /* 사용자 입력은 클릭으로만 받는다. TileView 선택은 ViewModel 선택을 보여 주기만 한다 */
            List->OnItemClicked().AddUObject(this, &ThisClass::HandleListItemClicked);
        }

        if (Group.Slots.IsEmpty())
        {
            UE_LOG(LogROPGame, Warning, TEXT("Inventory[%s] found no lists named %s1.."), *GetName(), *Pair.Value.ListPrefix);
        }
    }

    ClearAllSlots();
}

USizeBox* UROPWidgetInventory::WrapInSizeBox(UTileView* List)
{
    if (USizeBox* Existing = Cast<USizeBox>(List->GetParent()))
    {
        return Existing;
    }

    UPanelWidget* Parent = List->GetParent();
    if (!Parent || !WidgetTree)
    {
        return nullptr;
    }

    /* 원래 ScrollBox 칸 설정(아래 여백 등)을 SizeBox 칸으로 옮긴다 */
    const int32 Index = Parent->GetChildIndex(List);
    FMargin SlotPadding;
    EHorizontalAlignment HAlign = HAlign_Fill;
    if (const UScrollBoxSlot* OldSlot = Cast<UScrollBoxSlot>(List->Slot))
    {
        SlotPadding = OldSlot->GetPadding();
        HAlign = OldSlot->GetHorizontalAlignment();
    }

    List->RemoveFromParent();

    USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
    if (UScrollBoxSlot* NewSlot = Cast<UScrollBoxSlot>(Parent->InsertChildAt(Index, SizeBox)))
    {
        NewSlot->SetPadding(SlotPadding);
        NewSlot->SetHorizontalAlignment(HAlign);
    }
    SizeBox->AddChild(List);

    return SizeBox;
}

void UROPWidgetInventory::ClearAllSlots()
{
    for (TPair<EROPInventoryEntryType, FROPInventoryListGroup>& Pair : ListGroups)
    {
        FROPInventoryListGroup& Group = Pair.Value;
        ROPInventoryWidget::SetShown(Group.Group, false);

        for (FROPInventoryListSlot& ListSlot : Group.Slots)
        {
            if (ListSlot.Section)
            {
                ListSlot.Section->RemoveAllFieldValueChangedDelegates(this);
                ListSlot.Section = nullptr;
            }
            if (ListSlot.List)
            {
                ListSlot.List->ClearListItems();
            }
            ROPInventoryWidget::SetShown(ListSlot.SubTitle, false);
            ROPInventoryWidget::SetShown(ListSlot.SizeBox ? static_cast<UWidget*>(ListSlot.SizeBox.Get()) : ListSlot.List.Get(), false);
        }
    }

    bHasActiveGroup = false;
}

void UROPWidgetInventory::FillSlot(FROPInventoryListSlot& ListSlot)
{
    if (!ListSlot.Section || !ListSlot.List)
    {
        return;
    }

    /* 소제목 */
    if (const UUserWidget* SubTitleWidget = Cast<UUserWidget>(ListSlot.SubTitle))
    {
        if (UTextBlock* Text = Cast<UTextBlock>(SubTitleWidget->GetWidgetFromName(SubTitleTextName)))
        {
            Text->SetText(ListSlot.Section->GetTitle());
        }
    }
    ROPInventoryWidget::SetShown(ListSlot.SubTitle, true, ESlateVisibility::HitTestInvisible);

    /* 칸 (섹션 ViewModel이 이미 정렬해 두었다) */
    TArray<UObject*> Items;
    Items.Reserve(ListSlot.Section->GetItems().Num());
    for (UROPViewModelInventoryItem* Item : ListSlot.Section->GetItems())
    {
        Items.Add(Item);
    }
    ListSlot.List->SetListItems(Items);

    /* 높이 : TileView는 한 줄 높이만 원하므로 SizeBox로 줄 수만큼 맞춘다 */
    if (ListSlot.SizeBox)
    {
        const int32 Rows = FMath::DivideAndRoundUp(Items.Num(), ColumnCount);
        ListSlot.SizeBox->SetHeightOverride(Rows * ListSlot.List->GetEntryHeight());
    }

    /* 칸을 클릭할 수 있어야 하므로 Visible */
    ListSlot.List->SetVisibility(ESlateVisibility::Visible);
    ROPInventoryWidget::SetShown(ListSlot.SizeBox, true);
}

FROPInventoryListGroup* UROPWidgetInventory::GetActiveGroup()
{
    return bHasActiveGroup ? ListGroups.Find(ActiveEntryType) : nullptr;
}

void UROPWidgetInventory::HandleListItemClicked(UObject* Item)
{
    UROPViewModelInventoryItem* ItemViewModel = Cast<UROPViewModelInventoryItem>(Item);
    if (!InventoryViewModel || !ItemViewModel)
    {
        return;
    }

    /* 같은 아이템이면 ViewModel이 SelectedItem을 알리지 않는다 */
    const bool bAlreadySelected = InventoryViewModel->GetSelectedItem() == ItemViewModel;

    /* 사용자가 고른 칸 : 새 아이템 표시를 끈다 */
    InventoryViewModel->SelectItem(ItemViewModel);

    /* 알림이 오지 않으므로 TileView 선택을 직접 맞춘다 (Ctrl+클릭으로 선택이 풀린 경우 포함) */
    if (bAlreadySelected)
    {
        RefreshSelectedItem();
    }
}
#pragma endregion

#pragma region [ItemMenu]
TArray<EROPInventoryMenuAction> UROPWidgetInventory::GetMenuActions(const UROPViewModelInventoryItem* Item) const
{
    TArray<EROPInventoryMenuAction> Actions;
    if (Item)
    {
        if (Item->CanUseFromMenu())
        {
            Actions.Add(EROPInventoryMenuAction::Use);
        }
        if (GetEquipStartSlot(Item).IsValid())
        {
            Actions.Add(EROPInventoryMenuAction::MoveToEquipment);
        }

        /* 할 수 있는 일이 있을 때만 붙인다 (취소만 있는 메뉴는 열지 않는다) */
        if (!Actions.IsEmpty())
        {
            Actions.Add(EROPInventoryMenuAction::Cancel);
        }
    }
    return Actions;
}

FGameplayTag UROPWidgetInventory::GetEquipStartSlot(const UROPViewModelInventoryItem* Item) const
{
    if (Item)
    {
        for (const TPair<FGameplayTag, FGameplayTag>& Pair : EquipStartSlots)
        {
            if (Item->CanEquipToGroup(Pair.Key))
            {
                return Pair.Value;
            }
        }
    }
    return FGameplayTag();
}

void UROPWidgetInventory::OpenItemMenu()
{
    UROPViewModelInventoryItem* Item = InventoryViewModel ? InventoryViewModel->GetSelectedItem() : nullptr;
    if (!ItemMenu || !Item)
    {
        return;
    }

    ItemMenuActions = GetMenuActions(Item);
    if (ItemMenuActions.IsEmpty())
    {
        return;
    }

    TArray<FText> Labels;
    for (const EROPInventoryMenuAction Action : ItemMenuActions)
    {
        /* 고른 번호로 ItemMenuActions를 찾으므로 항목마다 글자를 꼭 하나씩 넣는다 */
        FText Label;
        switch (Action)
        {
        case EROPInventoryMenuAction::Use:
            Label = NSLOCTEXT("ROPInventory", "MenuUse", "사용");
            break;
        case EROPInventoryMenuAction::MoveToEquipment:
            Label = NSLOCTEXT("ROPInventory", "MenuMoveToEquipment", "장비로 이동");
            break;
        case EROPInventoryMenuAction::Cancel:
            Label = NSLOCTEXT("ROPInventory", "MenuCancel", "취소");
            break;
        }
        Labels.Add(Label);
    }

    /* 선택한 칸의 오른쪽 아래 (칸 위젯을 못 찾으면 화면 가운데) */
    const FGeometry& WindowGeometry = GetCachedGeometry();
    const FVector2D AreaSize = WindowGeometry.GetLocalSize();
    FVector2D Position = AreaSize * 0.5;

    if (const FROPInventoryListGroup* Group = GetActiveGroup())
    {
        for (const FROPInventoryListSlot& ListSlot : Group->Slots)
        {
            if (!ListSlot.List || !ListSlot.Section || !ListSlot.Section->GetItems().Contains(Item))
            {
                continue;
            }

            if (const UUserWidget* EntryWidget = ListSlot.List->GetEntryWidgetFromItem(Item))
            {
                const FGeometry& EntryGeometry = EntryWidget->GetCachedGeometry();
                const FVector2D Corner = EntryGeometry.LocalToAbsolute(EntryGeometry.GetLocalSize());
                Position = WindowGeometry.AbsoluteToLocal(Corner);
            }
            break;
        }
    }

    ItemMenu->OpenMenu(Labels, Position, AreaSize);
}

void UROPWidgetInventory::HandleItemMenuConfirmed(int32 Index)
{
    if (!ItemMenuActions.IsValidIndex(Index))
    {
        return;
    }

    switch (ItemMenuActions[Index])
    {
    case EROPInventoryMenuAction::Use:
        /* 이 안에서 인벤토리 창이 닫힌다 */
        if (InventoryViewModel)
        {
            InventoryViewModel->RequestUse();
        }
        break;
    case EROPInventoryMenuAction::MoveToEquipment:
        MoveToEquipment();
        break;
    case EROPInventoryMenuAction::Cancel:
        /* 메뉴는 이미 닫혔다 */
        break;
    }
}

void UROPWidgetInventory::MoveToEquipment()
{
    const UROPViewModelInventoryItem* Item = InventoryViewModel ? InventoryViewModel->GetSelectedItem() : nullptr;
    if (!Item)
    {
        return;
    }

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelEquipment::StaticClass();
        Context.ContextName = EquipmentViewModelName;
        if (UROPViewModelEquipment* EquipmentViewModel = Cast<UROPViewModelEquipment>(Collection->FindViewModelInstance(Context)))
        {
            /* 아이템은 장비 창에서 다시 고르므로 항상 첫 슬롯에서 시작한다 */
            EquipmentViewModel->SetStartSlot(GetEquipStartSlot(Item));
        }
    }

    OpenWindowOnTop(EquipmentWindowName);
}

void UROPWidgetInventory::RefreshSelectButton()
{
    const bool bShow = InventoryViewModel && !GetMenuActions(InventoryViewModel->GetSelectedItem()).IsEmpty();
    ROPInventoryWidget::SetShown(Btn_Select, bShow, ESlateVisibility::Visible);
}
#pragma endregion

#pragma region [Input]
void UROPWidgetInventory::MoveSelection(int32 DeltaX, int32 DeltaY)
{
    FROPInventoryListGroup* Group = GetActiveGroup();
    if (!InventoryViewModel || !Group)
    {
        return;
    }

    /* 보이는 칸을 줄 단위로 펼친다 (섹션마다 새 줄에서 시작) */
    TArray<TArray<UROPViewModelInventoryItem*>> Rows;
    for (const FROPInventoryListSlot& ListSlot : Group->Slots)
    {
        if (!ListSlot.Section)
        {
            continue;
        }

        const TArray<TObjectPtr<UROPViewModelInventoryItem>>& Items = ListSlot.Section->GetItems();
        for (int32 Index = 0; Index < Items.Num(); ++Index)
        {
            if (Index % ColumnCount == 0)
            {
                Rows.AddDefaulted();
            }
            Rows.Last().Add(Items[Index]);
        }
    }

    if (Rows.IsEmpty())
    {
        return;
    }

    /* 지금 선택 위치 (없으면 첫 칸을 고른다) */
    const UROPViewModelInventoryItem* Current = InventoryViewModel->GetSelectedItem();
    int32 Row = INDEX_NONE;
    int32 Column = INDEX_NONE;
    for (int32 RowIndex = 0; RowIndex < Rows.Num() && Row == INDEX_NONE; ++RowIndex)
    {
        const int32 Found = Rows[RowIndex].IndexOfByKey(Current);
        if (Found != INDEX_NONE)
        {
            Row = RowIndex;
            Column = Found;
        }
    }

    if (Row == INDEX_NONE)
    {
        InventoryViewModel->SelectItem(Rows[0][0]);
        return;
    }

    if (DeltaY != 0)
    {
        /* 위아래 : 끝에서 멈춘다. 다음 줄이 짧으면 그 줄의 마지막 칸 */
        Row = FMath::Clamp(Row + DeltaY, 0, Rows.Num() - 1);
        Column = FMath::Min(Column, Rows[Row].Num() - 1);
    }
    else if (DeltaX != 0)
    {
        /* 좌우 : 줄 끝에서 다음 / 이전 줄로 이어진다. 처음과 마지막에서 멈춘다 */
        Column += DeltaX;
        if (Column < 0 && Row > 0)
        {
            --Row;
            Column = Rows[Row].Num() - 1;
        }
        else if (Column >= Rows[Row].Num() && Row < Rows.Num() - 1)
        {
            ++Row;
            Column = 0;
        }
        Column = FMath::Clamp(Column, 0, Rows[Row].Num() - 1);
    }

    UROPViewModelInventoryItem* Target = Rows[Row][Column];
    if (Target != Current)
    {
        InventoryViewModel->SelectItem(Target);
    }
}

void UROPWidgetInventory::HandleItemInfoClicked()
{
    if (ItemInfo)
    {
        ItemInfo->NextPage();
    }
}

void UROPWidgetInventory::HandleBackClicked()
{
    RequestClose();
}
#pragma endregion