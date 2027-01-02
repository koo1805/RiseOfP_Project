#include "ROPWidgetEquipment.h"
#include "ROPWidgetItemInfo.h"
#include <Components/PanelWidget.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <UI/ViewModel/ROPViewModelEquipment.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/Inventory/ROPWidgetInventoryItemEntry.h>
#include <Components/ScrollBox.h>
#include <Components/ScrollBoxSlot.h>
#include <Components/SizeBox.h>
#include <Components/TextBlock.h>
#include <Components/Image.h>
#include <Components/TileView.h>
#include <Engine/Texture2D.h>
#include <Blueprint/WidgetTree.h>


UROPWidgetEquipment::UROPWidgetEquipment(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SlotBindings.Emplace(TEXT("Slot_Weapon_1"), ROPGameplayTags::Item_EquipmentSlots_Weapons_1, 0);
    SlotBindings.Emplace(TEXT("Slot_Weapon_2"), ROPGameplayTags::Item_EquipmentSlots_Weapons_2, 0);
    SlotBindings.Emplace(TEXT("Slot_SlaveArm_1"), ROPGameplayTags::Item_EquipmentSlots_LegionArm_1, 0);
    SlotBindings.Emplace(TEXT("Belt1_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_1, 1);
    SlotBindings.Emplace(TEXT("Belt1_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_2, 1);
    SlotBindings.Emplace(TEXT("Belt1_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_3, 1);
    SlotBindings.Emplace(TEXT("Belt2_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_1, 2);
    SlotBindings.Emplace(TEXT("Belt2_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_2, 2);
    SlotBindings.Emplace(TEXT("Belt2_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_3, 2);
    SlotBindings.Emplace(TEXT("Slot_Costume_Head"), ROPGameplayTags::Item_EquipmentSlots_Costume_Head_1, 3);
    SlotBindings.Emplace(TEXT("Slot_Costume_Eye"), ROPGameplayTags::Item_EquipmentSlots_Costume_Eyewear_1, 3);
    SlotBindings.Emplace(TEXT("Slot_Costume_Body"), ROPGameplayTags::Item_EquipmentSlots_Costume_Body_1, 3);

    UnusedWidgetNames = {
        TEXT("Slot_Weapon_3"),
        TEXT("Slot_SlaveArm_2"), TEXT("Slot_SlaveArm_3"),
        TEXT("SubTitle_Gear"), TEXT("Slot_Ear_1"), TEXT("Slot_Ear_2"), TEXT("Slot_Ear_3"), TEXT("Slot_Ear_4"), TEXT("Slot_Ear_5"),
        TEXT("SubTitle_Frame"), TEXT("Slot_Upper"), TEXT("Slot_Head"), TEXT("Slot_Lower"), TEXT("Slot_Foot"),
        TEXT("Belt1_3"), TEXT("Belt1_4"), TEXT("Belt2_3"), TEXT("Belt2_4"),
        TEXT("List_InvenWeapon"), TEXT("UIW_HasItem_Counter"),
        TEXT("Inven_SlotChangeTab"), TEXT("Inven_BeltPouchTab"), TEXT("Img_WeaponSlot"),
        TEXT("Btn_Rotate_L"), TEXT("Btn_Rotate_R"), TEXT("Btn_Scroll"), TEXT("Btn_ChaInfo"),
    };
    
    SubTitleTexts.Add(TEXT("SubTitle_Weapon"), NSLOCTEXT("ROPEquipment", "Weapon", "무기"));
    SubTitleTexts.Add(TEXT("SubTitle_SlaveArm"), NSLOCTEXT("ROPEquipment", "LegionArm", "리전 암"));
    SubTitleTexts.Add(TEXT("SubTitle_Belt_1"), NSLOCTEXT("ROPEquipment", "BeltRow1", "상단 벨트"));
    SubTitleTexts.Add(TEXT("SubTitle_Belt_2"), NSLOCTEXT("ROPEquipment", "BeltRow2", "하단 벨트"));
    SubTitleTexts.Add(TEXT("SubTitle_Head"), NSLOCTEXT("ROPEquipment", "CostumeHead", "모자·가면 / 안경"));
    SubTitleTexts.Add(TEXT("SubTitle_Body"), NSLOCTEXT("ROPEquipment", "CostumeBody", "의상"));
}

void UROPWidgetEquipment::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (const FName& WidgetName : UnusedWidgetNames)
    {
        if (UWidget* Widget = GetWidgetFromName(WidgetName))
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    if (Inven_Group)
    {
        Inven_Group->SetVisibility(ESlateVisibility::Collapsed);
    }

    InitSlots();
    InitSubTitles();
    InitCandidateSections();

    if (Text_Inven)
    {
        Text_Inven->SetText(SelectItemTitle);
    }
    if (Btn_Equip)
    {
        Btn_Equip->OnClicked.AddUObject(this, &ThisClass::HandleEquipClicked);
    }
    if (Btn_Unequip)
    {
        Btn_Unequip->OnClicked.AddUObject(this, &ThisClass::HandleUnequipClicked);
    }

    if (Btn_Back)
    {
        Btn_Back->SetKeyButton(TEXT("Esc"), NSLOCTEXT("ROPEquipment", "Back", "뒤로"));
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::HandleBackClicked);
    }
    
    if (Btn_ItemInfo)
    {
        Btn_ItemInfo->SetKeyButton(TEXT("F"), NSLOCTEXT("ROPEquipment", "ItemInfo", "정보 전환"));
        Btn_ItemInfo->OnClicked.AddUObject(this, &ThisClass::HandleItemInfoClicked);
    }
}

void UROPWidgetEquipment::NativeConstruct()
{
    /* 기반 : BP Tabs로 탭 목록, 첫 탭 패널, 열림 연출, 포커스 */
    Super::NativeConstruct();

    BindEquipmentViewModel();
}

void UROPWidgetEquipment::NativeDestruct()
{
    UnbindEquipmentViewModel();

    Super::NativeDestruct();
}

void UROPWidgetEquipment::NativeOnTabRequested(int32 TabIndex)
{
    /* 아이템을 고르는 중에는 탭을 바꾸지 않는다 (탭 바도 숨겨져 있다) */
    if (IsSelectingItem() || TabIndex == GetSelectedTab())
    {
        return;
    }

    Super::NativeOnTabRequested(TabIndex);
    SelectFirstSlot();
}

FReply UROPWidgetEquipment::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 칸 이동은 누르고 있으면 반복한다 */
    int32 DeltaX = 0;
    int32 DeltaY = 0;
    if (Key == EKeys::Up || Key == EKeys::W)            { DeltaY = -1; }
    else if (Key == EKeys::Down || Key == EKeys::S)     { DeltaY = 1; }
    else if (Key == EKeys::Left || Key == EKeys::A)     { DeltaX = -1; }
    else if (Key == EKeys::Right || Key == EKeys::D)    { DeltaX = 1; }

    if (DeltaX != 0 || DeltaY != 0)
    {
        if (IsSelectingItem())
        {
            MoveCandidateSelection(DeltaX, DeltaY);
        }
        else
        {
            MoveSlotSelection(DeltaX, DeltaY);
        }
        return FReply::Handled();
    }

    if (!InKeyEvent.IsRepeat())
    {
        if (Key == ItemInfoPageKey)
        {
            HandleItemInfoClicked();
            return FReply::Handled();
        }
        if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
        {
            HandleEquipClicked();
            return FReply::Handled();
        }
        if (Key == UnequipKey)
        {
            HandleUnequipClicked();
            return FReply::Handled();
        }
        if (Key == EKeys::Escape || Key == EKeys::BackSpace)
        {
            HandleBackClicked();
            return FReply::Handled();
        }
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

#pragma region [ViewModel]
void UROPWidgetEquipment::BindEquipmentViewModel()
{
    UnbindEquipmentViewModel();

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

    if (!EquipmentViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Equipment viewmodel [%s] not found. Widget[%s] shows nothing."), *EquipmentViewModelName.ToString(), *GetName());
    }
    else
    {
        using FDescriptor = UROPViewModelEquipment::FFieldNotificationClassDescriptor;
        const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleEquipmentFieldChanged);
        EquipmentViewModel->AddFieldValueChangedDelegate(FDescriptor::Slots, Delegate);
        EquipmentViewModel->AddFieldValueChangedDelegate(FDescriptor::SelectedSlotTag, Delegate);
        EquipmentViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsSelectingItem, Delegate);
        EquipmentViewModel->AddFieldValueChangedDelegate(FDescriptor::Candidates, Delegate);
        EquipmentViewModel->AddFieldValueChangedDelegate(FDescriptor::SelectedCandidate, Delegate);
    }

    bQuickSelect = TryBeginQuickSelect();
    if (!bQuickSelect)
    {
        /* 인벤토리의 "장비로 이동"으로 열었으면 정해 둔 슬롯의 탭에서 시작한다 */
        const int32 StartTabIndex = EquipmentViewModel ? FindTabOfSlot(EquipmentViewModel->ConsumeStartSlot()) : INDEX_NONE;
        if (StartTabIndex != INDEX_NONE)
        {
            ApplyTabSelection(StartTabIndex);
        }

        /* 지난번에 고른 슬롯이 그대로면 알림이 오지 않으므로 직접 맞춘다 */
        SelectFirstSlot();
        RefreshSlots();
    }
}

void UROPWidgetEquipment::UnbindEquipmentViewModel()
{
    if (EquipmentViewModel)
    {
        EquipmentViewModel->RemoveAllFieldValueChangedDelegates(this);
        EquipmentViewModel->EndSelectItem();
        EquipmentViewModel = nullptr;
    }
}

void UROPWidgetEquipment::HandleEquipmentFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelEquipment::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::Slots)
    {
        /* 창을 연 뒤에 인벤토리가 연결된 경우 */
        if (!EquipmentViewModel->GetSelectedSlotTag().IsValid())
        {
            SelectFirstSlot();
        }
        RefreshSlots();
    }
    else if (FieldId == FDescriptor::SelectedSlotTag)
    {
        RefreshSelectedSlot();
    }
    else if (FieldId == FDescriptor::bIsSelectingItem)
    {
        RefreshSelectMode();
    }
    else if (FieldId == FDescriptor::Candidates)
    {
        RefreshCandidates();
    }
    else if (FieldId == FDescriptor::SelectedCandidate)
    {
        RefreshSelectedCandidate();
    }
}
#pragma endregion

#pragma region [Slots]
void UROPWidgetEquipment::InitSlots()
{
    for (const FROPEquipmentSlotBinding& Binding : SlotBindings)
    {
        UROPWidgetInventoryItemEntry* SlotWidget = Cast<UROPWidgetInventoryItemEntry>(GetWidgetFromName(Binding.WidgetName));
        if (!SlotWidget || !Binding.SlotTag.IsValid())
        {
            UE_LOG(LogROPGame, Warning, TEXT("Equipment[%s] slot widget [%s] not found or has no slot tag"), *GetName(), *Binding.WidgetName.ToString());
            continue;
        }

        SlotWidget->InitAsSlot();
        SlotWidget->OnSlotClicked.AddUObject(this, &ThisClass::HandleSlotClicked, Binding.SlotTag);
        SlotWidgets.Add(Binding.SlotTag, SlotWidget);
    }
}

void UROPWidgetEquipment::RefreshSlots()
{
    for (const TPair<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>>& Pair : SlotWidgets)
    {
        const bool bHasSlot = EquipmentViewModel && EquipmentViewModel->HasSlot(Pair.Key);

        /* 칸 BP 기본값이 SelfHitTestInvisible이라 마우스를 받도록 Visible로 바꾼다 */
        Pair.Value->SetVisibility(bHasSlot ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
        Pair.Value->SetSlotItem(bHasSlot ? EquipmentViewModel->GetSlotItem(Pair.Key) : nullptr);
    }

    RefreshSelectedSlot();
}

void UROPWidgetEquipment::RefreshSelectedSlot()
{
    const FGameplayTag SelectedTag = EquipmentViewModel ? EquipmentViewModel->GetSelectedSlotTag() : FGameplayTag();
    for (const TPair<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>>& Pair : SlotWidgets)
    {
        Pair.Value->SetSlotSelected(Pair.Key == SelectedTag);
    }
    RefreshItemInfo();
}

void UROPWidgetEquipment::InitSubTitles()
{
    for (const TPair<FName, FText>& Pair : SubTitleTexts)
    {
        const UUserWidget* SubTitleWidget = Cast<UUserWidget>(GetWidgetFromName(Pair.Key));
        UTextBlock* Text = SubTitleWidget ? Cast<UTextBlock>(SubTitleWidget->GetWidgetFromName(SubTitleTextName)) : nullptr;
        if (!Text)
        {
            UE_LOG(LogROPGame, Warning, TEXT("Equipment[%s] subtitle [%s] not found"), *GetName(), *Pair.Key.ToString());
            continue;
        }
        Text->SetText(Pair.Value);
    }

    for (const TPair<FName, TSoftObjectPtr<UTexture2D>>& Pair : SubTitleIcons)
    {
        if (Pair.Value.IsNull())
        {
            continue;
        }

        const UUserWidget* SubTitleWidget = Cast<UUserWidget>(GetWidgetFromName(Pair.Key));
        UImage* IconImage = SubTitleWidget ? Cast<UImage>(SubTitleWidget->GetWidgetFromName(SubTitleIconName)) : nullptr;
        if (!IconImage)
        {
            UE_LOG(LogROPGame, Warning, TEXT("Equipment[%s] subtitle icon [%s] not found"), *GetName(), *Pair.Key.ToString());
            continue;
        }
        IconImage->SetBrushFromSoftTexture(Pair.Value, false);
    }
}

TArray<TArray<FGameplayTag>> UROPWidgetEquipment::BuildSlotRows() const
{
    TArray<TArray<FGameplayTag>> Rows;
    if (!EquipmentViewModel)
    {
        return Rows;
    }

    /* 패널이 없는 탭이면 모든 칸을 쓴다 */
    const int32 TabIndex = GetSelectedTab();
    UWidget* Panel = Tabs.IsValidIndex(TabIndex) ? GetWidgetFromName(Tabs[TabIndex].PanelName) : nullptr;

    int32 LastRow = INDEX_NONE;
    for (const FROPEquipmentSlotBinding& Binding : SlotBindings)
    {
        const TObjectPtr<UROPWidgetInventoryItemEntry>* SlotWidget = SlotWidgets.Find(Binding.SlotTag);
        if (!SlotWidget || !EquipmentViewModel->HasSlot(Binding.SlotTag) || (Panel && !(*SlotWidget)->IsChildOf(Panel)))
        {
            continue;
        }

        if (Rows.IsEmpty() || Binding.Row != LastRow)
        {
            Rows.AddDefaulted();
            LastRow = Binding.Row;
        }
        Rows.Last().Add(Binding.SlotTag);
    }
    return Rows;
}

void UROPWidgetEquipment::SelectFirstSlot()
{
    const TArray<TArray<FGameplayTag>> Rows = BuildSlotRows();
    if (!Rows.IsEmpty())
    {
        EquipmentViewModel->SelectSlot(Rows[0][0]);
    }
}

void UROPWidgetEquipment::HandleSlotClicked(FGameplayTag SlotTag)
{
    if (EquipmentViewModel)
    {
        EquipmentViewModel->SelectSlot(SlotTag);
    }
}

void UROPWidgetEquipment::MoveSlotSelection(int32 DeltaX, int32 DeltaY)
{
    const TArray<TArray<FGameplayTag>> Rows = BuildSlotRows();
    if (Rows.IsEmpty())
    {
        return;
    }

    /* 지금 선택 위치 (없으면 첫 칸을 고른다) */
    const FGameplayTag CurrentTag = EquipmentViewModel->GetSelectedSlotTag();
    int32 Row = INDEX_NONE;
    int32 Column = INDEX_NONE;
    for (int32 RowIndex = 0; RowIndex < Rows.Num() && Row == INDEX_NONE; ++RowIndex)
    {
        const int32 Found = Rows[RowIndex].IndexOfByKey(CurrentTag);
        if (Found != INDEX_NONE)
        {
            Row = RowIndex;
            Column = Found;
        }
    }
    if (Row == INDEX_NONE)
    {
        EquipmentViewModel->SelectSlot(Rows[0][0]);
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
        /* 좌우 : 같은 줄 안에서만 움직이고 양 끝에서 멈춘다 */
        Column = FMath::Clamp(Column + DeltaX, 0, Rows[Row].Num() - 1);
    }

    EquipmentViewModel->SelectSlot(Rows[Row][Column]);
}
#pragma endregion

#pragma region [ItemInfo]
void UROPWidgetEquipment::RefreshItemInfo()
{
    /* 고르는 중이면 후보, 아니면 슬롯에 장착된 아이템 */
    UROPViewModelInventoryItem* ShownItem = nullptr;
    if (EquipmentViewModel)
    {
        ShownItem = IsSelectingItem()
            ? EquipmentViewModel->GetSelectedCandidate()
            : EquipmentViewModel->GetSlotItem(EquipmentViewModel->GetSelectedSlotTag());
    }

    if (ItemInfo_Equip)
    {
        ItemInfo_Equip->SetItem(ShownItem, ShownItem ? EquipmentViewModel->GetCategoryText(ShownItem) : FText::GetEmpty());
        ItemInfo_Equip->SetVisibility(ShownItem ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (Btn_ItemInfo)
    {
        const bool bHasPages = ShownItem && ItemInfo_Equip && ItemInfo_Equip->GetPageCount() > 1;
        Btn_ItemInfo->SetVisibility(bHasPages ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }

    RefreshEquipButtons();
}

void UROPWidgetEquipment::HandleItemInfoClicked()
{
    if (ItemInfo_Equip)
    {
        ItemInfo_Equip->NextPage();
    }
}
#pragma endregion

#pragma region [SelectItem]
void UROPWidgetEquipment::InitCandidateSections()
{
    for (int32 Number = 1; ; ++Number)
    {
        /* 위젯 유효성 검사 - 설정된 FName으로 위젯 이름이 되어있는지 확인 */
        UTileView* List = Cast<UTileView>(GetWidgetFromName(*FString::Printf(TEXT("List_InvenItemSmall_%d"), Number)));
        if (!List)
        {
            break;
        }

        /* 하위 섹션 이름 가져오기 */
        UWidget* SubTitle = GetWidgetFromName(*FString::Printf(TEXT("SmallList_SubTitle_%d"), Number));
        if (SubTitle)
        {
            SubTitle->SetVisibility(ESlateVisibility::Collapsed);
        }

        /* 쓰지 않는 쌍 */
        if (Number > MaxCandidateSections)
        {
            List->SetVisibility(ESlateVisibility::Collapsed);
            continue;
        }

        FROPCandidateSection& Section = CandidateSections.AddDefaulted_GetRef();
        Section.SubTitle = SubTitle;
        Section.List = List;
        Section.SizeBox = WrapInSizeBox(List);

        List->OnItemClicked().AddUObject(this, &ThisClass::HandleCandidateClicked);
    }
    
    LargeCandidateList = Cast<UTileView>(GetWidgetFromName(TEXT("List_InvenItemLarge")));
    if (LargeCandidateList)
    {
        /* 원작 BP는 휠 배율이 0이라 마우스 휠로 움직이지 않는다 */
        LargeCandidateList->SetWheelScrollMultiplier(1.f);
        LargeCandidateList->SetVisibility(ESlateVisibility::Collapsed);
        LargeCandidateList->OnItemClicked().AddUObject(this, &ThisClass::HandleCandidateClicked);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("Equipment[%s] large candidate list not found"), *GetName());
    }

    if (CandidateSections.IsEmpty())
    {
        UE_LOG(LogROPGame, Warning, TEXT("Equipment[%s] candidate lists not found"), *GetName());
    }
}

USizeBox* UROPWidgetEquipment::WrapInSizeBox(UTileView* List)
{
    /* ScrollBox 안의 TileView는 한 줄 높이만 차지하므로 SizeBox로 높이를 정한다 */
    UPanelWidget* Parent = List->GetParent();
    if (!Parent || !WidgetTree)
    {
        return nullptr;
    }

    /* 원래 ScrollBox 칸 설정(자리, 여백, 가로 정렬)을 SizeBox 칸으로 옮긴다 */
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

TArray<TArray<UROPViewModelInventoryItem*>> UROPWidgetEquipment::BuildCandidateGroups() const
{
    TArray<TArray<UROPViewModelInventoryItem*>> Groups;
    const bool bLarge = UsesLargeCandidateList();
    if (!EquipmentViewModel || (!bLarge && CandidateSections.IsEmpty()))
    {
        return Groups;
    }

    /* 후보는 이미 섹션 순서로 정렬돼 있으므로 값이 바뀌는 곳에서 나눈다. 큰 칸 목록은 하나뿐이라 나누지 않는다 */
    int32 LastOrder = INDEX_NONE;
    for (const TObjectPtr<UROPViewModelInventoryItem>& Item : EquipmentViewModel->GetCandidates())
    {
        const int32 Order = EquipmentViewModel->GetSectionOrder(Item.Get());
        if (Groups.IsEmpty() || (!bLarge && Order != LastOrder && Groups.Num() < CandidateSections.Num()))
        {
            Groups.AddDefaulted();
        }
        LastOrder = Order;
        Groups.Last().Add(Item.Get());
    }
    return Groups;
}

bool UROPWidgetEquipment::UsesLargeCandidateList() const
{
    return LargeCandidateList && EquipmentViewModel
        && EquipmentViewModel->GetSelectedSlotTag().MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Costume);
}

void UROPWidgetEquipment::RefreshSelectMode()
{
    const bool bSelecting = IsSelectingItem();

    /* 지금 탭의 슬롯 패널을 되살린 뒤, 고르는 중이면 다시 숨긴다 */
    const int32 TabIndex = GetSelectedTab();
    ApplyTabSelection(TabIndex);
    if (bSelecting && Tabs.IsValidIndex(TabIndex))
    {
        if (UWidget* Panel = GetWidgetFromName(Tabs[TabIndex].PanelName))
        {
            Panel->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    if (Group_Tab)
    {
        Group_Tab->SetVisibility(bSelecting ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    }
    if (Inven_Group)
    {
        Inven_Group->SetVisibility(bSelecting ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }

    RefreshCandidates();

    /* 숨긴 목록에 포커스가 남으면 키 입력이 끊긴다 */
    SetKeyboardFocus();
}

void UROPWidgetEquipment::RefreshCandidates()
{
    const TArray<TArray<UROPViewModelInventoryItem*>> Groups = BuildCandidateGroups();
    const bool bLarge = UsesLargeCandidateList();

    for (int32 Index = 0; Index < CandidateSections.Num(); ++Index)
    {
        const FROPCandidateSection& Section = CandidateSections[Index];
        const bool bShow = !bLarge && Groups.IsValidIndex(Index);

        TArray<UObject*> Items;
        if (bShow)
        {
            for (UROPViewModelInventoryItem* Item : Groups[Index])
            {
                Items.Add(Item);
            }
        }

        /* BP 기본값이 Collapsed이고, 칸을 클릭할 수 있어야 하므로 Visible */
        Section.List->SetListItems(Items);
        Section.List->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

        if (Section.SizeBox)
        {
            const int32 Rows = FMath::DivideAndRoundUp(Items.Num(), CandidateColumnCount);
            Section.SizeBox->SetHeightOverride(Rows * Section.List->GetEntryHeight());
            Section.SizeBox->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        }

        if (Section.SubTitle)
        {
            const UUserWidget* SubTitleWidget = Cast<UUserWidget>(Section.SubTitle);
            UTextBlock* Text = SubTitleWidget ? Cast<UTextBlock>(SubTitleWidget->GetWidgetFromName(CandidateSubTitleTextName)) : nullptr;
            if (bShow && Text)
            {
                Text->SetText(EquipmentViewModel->GetCategoryText(Groups[Index][0]));
            }
            Section.SubTitle->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
    
    if (LargeCandidateList)
    {
        const bool bShowLarge = bLarge && !Groups.IsEmpty();

        TArray<UObject*> Items;
        if (bShowLarge)
        {
            for (UROPViewModelInventoryItem* Item : Groups[0])
            {
                Items.Add(Item);
            }
        }

        LargeCandidateList->SetListItems(Items);
        LargeCandidateList->SetVisibility(bShowLarge ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }

    if (NoContents)
    {
        NoContents->SetVisibility(Groups.IsEmpty() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    RefreshSelectedCandidate();
}

void UROPWidgetEquipment::RefreshSelectedCandidate()
{
    UROPViewModelInventoryItem* Candidate = EquipmentViewModel ? EquipmentViewModel->GetSelectedCandidate() : nullptr;
    const TArray<TArray<UROPViewModelInventoryItem*>> Groups = BuildCandidateGroups();
    const bool bLarge = UsesLargeCandidateList();

    /* 고른 아이템이 있는 섹션만 선택하고 나머지 섹션의 선택은 푼다 */
    for (int32 Index = 0; Index < CandidateSections.Num(); ++Index)
    {
        const FROPCandidateSection& Section = CandidateSections[Index];
        if (bLarge || !Candidate || !Groups.IsValidIndex(Index) || !Groups[Index].Contains(Candidate))
        {
            Section.List->ClearSelection();
            continue;
        }

        Section.List->SetSelectedItem(Candidate);

        /* 칸 위젯이 아직 없으면 그 섹션이 보이게 스크롤한다 */
        UScrollBox* ScrollBox = Section.SizeBox ? Cast<UScrollBox>(Section.SizeBox->GetParent()) : nullptr;
        if (ScrollBox)
        {
            UWidget* Target = Section.List->GetEntryWidgetFromItem(Candidate);
            if (!Target)
            {
                Target = Section.SizeBox;
            }
            ScrollBox->ScrollWidgetIntoView(Target, false, EDescendantScrollDestination::IntoView);
        }
    }

    if (LargeCandidateList)
    {
        if (bLarge && Candidate)
        {
            LargeCandidateList->SetSelectedItem(Candidate);
            LargeCandidateList->RequestScrollItemIntoView(Candidate);
        }
        else
        {
            LargeCandidateList->ClearSelection();
        }
    }
    
    RefreshItemInfo();
}

void UROPWidgetEquipment::RefreshEquipButtons()
{
    const bool bCanSelect = CanSelectItemForSlot();
    const bool bSelecting = IsSelectingItem();

    if (Btn_Equip)
    {
        bool bShow = bCanSelect;
        if (bCanSelect && bSelecting)
        {
            /* 이미 이 슬롯에 있는 아이템이면 장착할 필요가 없다 */
            const UROPViewModelInventoryItem* Candidate = EquipmentViewModel->GetSelectedCandidate();
            bShow = Candidate && Candidate->GetEquippedSlotTag() != EquipmentViewModel->GetSelectedSlotTag();
        }

        Btn_Equip->SetKeyButton(EquipKeyImageName, bSelecting
            ? NSLOCTEXT("ROPEquipment", "Equip", "장착")
            : NSLOCTEXT("ROPEquipment", "SelectItem", "아이템 선택"));
        Btn_Equip->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }

    if (Btn_Unequip)
    {
        /* 선택한 슬롯에 아이템이 있고, 비워 둘 수 있는 슬롯일 때만 (옷은 바꾸기만 한다) */
        const bool bShow = bCanSelect && EquipmentViewModel->CanUnequipSelectedSlot();
        Btn_Unequip->SetKeyButton(UnequipKeyImageName, NSLOCTEXT("ROPEquipment", "Unequip", "해제"));
        Btn_Unequip->SetVisibility(bShow ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetEquipment::HandleCandidateClicked(UObject* Item)
{
    if (EquipmentViewModel)
    {
        EquipmentViewModel->SelectCandidate(Cast<UROPViewModelInventoryItem>(Item));
    }

    /* 같은 아이템이면 알림이 없으므로 선택 표시를 직접 맞춘다 */
    RefreshSelectedCandidate();

    /* 클릭하면 TileView가 포커스를 가져간다. 키 입력을 이 창이 받도록 되찾는다 */
    SetKeyboardFocus();
}

void UROPWidgetEquipment::MoveCandidateSelection(int32 DeltaX, int32 DeltaY)
{
    /* 보이는 칸을 줄 단위로 펼친다 (섹션마다 새 줄에서 시작) */
    const TArray<TArray<UROPViewModelInventoryItem*>> Groups = BuildCandidateGroups();
    TArray<TArray<UROPViewModelInventoryItem*>> Rows;
    for (const TArray<UROPViewModelInventoryItem*>& Group : Groups)
    {
        for (int32 Index = 0; Index < Group.Num(); ++Index)
        {
            if (Index % CandidateColumnCount == 0)
            {
                Rows.AddDefaulted();
            }
            Rows.Last().Add(Group[Index]);
        }
    }
    if (Rows.IsEmpty())
    {
        return;
    }

    /* 지금 선택 위치 (없으면 첫 칸을 고른다) */
    int32 Row = INDEX_NONE;
    int32 Column = INDEX_NONE;
    for (int32 RowIndex = 0; RowIndex < Rows.Num() && Row == INDEX_NONE; ++RowIndex)
    {
        const int32 Found = Rows[RowIndex].IndexOfByKey(EquipmentViewModel->GetSelectedCandidate());
        if (Found != INDEX_NONE)
        {
            Row = RowIndex;
            Column = Found;
        }
    }

    if (Row == INDEX_NONE)
    {
        Row = 0;
        Column = 0;
    }
    else if (DeltaY != 0)
    {
        /* 위아래 : 섹션을 넘어 같은 열로. 줄이 짧으면 그 줄의 마지막 칸 */
        Row = FMath::Clamp(Row + DeltaY, 0, Rows.Num() - 1);
        Column = FMath::Min(Column, Rows[Row].Num() - 1);
    }
    else
    {
        /* 좌우 : 줄 끝에서 이전 / 다음 줄로 이어진다 */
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

    EquipmentViewModel->SelectCandidate(Rows[Row][Column]);
}

void UROPWidgetEquipment::HandleEquipClicked()
{
    if (!CanSelectItemForSlot())
    {
        return;
    }

    if (!IsSelectingItem())
    {
        EquipmentViewModel->BeginSelectItem();
        return;
    }

    /* ESC 메뉴에서 열었으면 장착하고 바로 메뉴로 돌아간다 */
    if (EquipmentViewModel->RequestEquipCandidate() && bQuickSelect)
    {
        RequestClose();
    }
}

void UROPWidgetEquipment::HandleUnequipClicked()
{
    /* 두 화면 모두 선택한 슬롯에 들어 있는 아이템을 해제한다 */
    if (CanSelectItemForSlot())
    {
        EquipmentViewModel->RequestUnequipSelectedSlot();
    }
}

bool UROPWidgetEquipment::IsSelectingItem() const
{
    return EquipmentViewModel && EquipmentViewModel->GetIsSelectingItem();
}

bool UROPWidgetEquipment::CanSelectItemForSlot() const
{
    if (!EquipmentViewModel)
    {
        return false;
    }

    const FGameplayTag SlotTag = EquipmentViewModel->GetSelectedSlotTag();
    return SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_QuickSlots)
        || SlotTag.MatchesTag(ROPGameplayTags::Item_EquipmentSlots_Costume);
}
#pragma endregion

void UROPWidgetEquipment::HandleBackClicked()
{
    /* 고르는 중이면 슬롯 보기로. ESC 메뉴에서 연 경우와 슬롯 보기에서는 창을 닫는다 */
    if (IsSelectingItem() && !bQuickSelect)
    {
        EquipmentViewModel->EndSelectItem();
        return;
    }

    RequestClose();
}

bool UROPWidgetEquipment::TryBeginQuickSelect()
{
    /* 창이 닫힐 때 항상 꺼지므로, 열릴 때 켜져 있으면 ESC 메뉴에서 슬롯을 골라 연 것이다 */
    if (!IsSelectingItem())
    {
        return false;
    }

    const int32 TabIndex = FindTabOfSlot(EquipmentViewModel->GetSelectedSlotTag());
    if (TabIndex == INDEX_NONE)
    {
        EquipmentViewModel->EndSelectItem();
        return false;
    }

    /* 목록 화면은 지금 탭의 패널을 숨기므로 슬롯이 있는 탭으로 먼저 맞춘다 */
    ApplyTabSelection(TabIndex);
    RefreshSlots();

    /* 구독 전에 켜진 값이라 알림이 오지 않으므로 직접 맞춘다 */
    RefreshSelectMode();
    return true;
}

int32 UROPWidgetEquipment::FindTabOfSlot(const FGameplayTag& SlotTag) const
{
    const TObjectPtr<UROPWidgetInventoryItemEntry>* SlotWidget = SlotWidgets.Find(SlotTag);
    if (!SlotWidget)
    {
        return INDEX_NONE;
    }

    for (int32 TabIndex = 0; TabIndex < Tabs.Num(); ++TabIndex)
    {
        UWidget* Panel = GetWidgetFromName(Tabs[TabIndex].PanelName);
        if (Panel && (*SlotWidget)->IsChildOf(Panel))
        {
            return TabIndex;
        }
    }
    return INDEX_NONE;
}
