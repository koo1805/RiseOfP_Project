#include "ROPWidgetEquipment.h"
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

#include "ROPWidgetItemInfo.h"
#include "Components/TextBlock.h"

UROPWidgetEquipment::UROPWidgetEquipment(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    SlotBindings.Emplace(TEXT("Slot_Weapon_1"), ROPGameplayTags::Item_EquipmentSlots_Weapons_1, 0);
    SlotBindings.Emplace(TEXT("Slot_Weapon_2"), ROPGameplayTags::Item_EquipmentSlots_Weapons_2, 0);
    SlotBindings.Emplace(TEXT("Belt1_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_1, 1);
    SlotBindings.Emplace(TEXT("Belt1_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_2, 1);
    SlotBindings.Emplace(TEXT("Belt1_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_3, 1);
    SlotBindings.Emplace(TEXT("Belt2_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_1, 2);
    SlotBindings.Emplace(TEXT("Belt2_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_2, 2);
    SlotBindings.Emplace(TEXT("Belt2_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_3, 2);

    UnusedWidgetNames = {
        TEXT("Slot_Weapon_3"),
        TEXT("SubTitle_SlaveArm"), TEXT("Slot_SlaveArm_1"), TEXT("Slot_SlaveArm_2"), TEXT("Slot_SlaveArm_3"),
        TEXT("SubTitle_Gear"), TEXT("Slot_Ear_1"), TEXT("Slot_Ear_2"), TEXT("Slot_Ear_3"), TEXT("Slot_Ear_4"), TEXT("Slot_Ear_5"),
        TEXT("SubTitle_Frame"), TEXT("Slot_Upper"), TEXT("Slot_Head"), TEXT("Slot_Lower"), TEXT("Slot_Foot"),
        TEXT("Belt1_3"), TEXT("Belt1_4"), TEXT("Belt2_3"), TEXT("Belt2_4"),
    };
    
    SubTitleTexts.Add(TEXT("SubTitle_Weapon"), NSLOCTEXT("ROPEquipment", "Weapon", "무기"));
    SubTitleTexts.Add(TEXT("SubTitle_Belt_1"), NSLOCTEXT("ROPEquipment", "BeltRow1", "상단 벨트"));
    SubTitleTexts.Add(TEXT("SubTitle_Belt_2"), NSLOCTEXT("ROPEquipment", "BeltRow2", "하단 벨트"));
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

    if (Btn_Back)
    {
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::HandleBackClicked);
    }
    
    if (Btn_ItemInfo)
    {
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
    if (TabIndex == GetSelectedTab())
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
    if (Key == EKeys::Up || Key == EKeys::W)
    {
        MoveSlotSelection(0, -1);
        return FReply::Handled();
    }
    if (Key == EKeys::Down || Key == EKeys::S)
    {
        MoveSlotSelection(0, 1);
        return FReply::Handled();
    }
    if (Key == EKeys::Left || Key == EKeys::A)
    {
        MoveSlotSelection(-1, 0);
        return FReply::Handled();
    }
    if (Key == EKeys::Right || Key == EKeys::D)
    {
        MoveSlotSelection(1, 0);
        return FReply::Handled();
    }
    
    if (Key == ItemInfoPageKey && !InKeyEvent.IsRepeat())
    {
        HandleItemInfoClicked();
        return FReply::Handled();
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
    }

    /* 지난번에 고른 슬롯이 그대로면 알림이 오지 않으므로 직접 맞춘다 */
    SelectFirstSlot();
    RefreshSlots();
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
    UROPViewModelInventoryItem* SlotItem = EquipmentViewModel
        ? EquipmentViewModel->GetSlotItem(EquipmentViewModel->GetSelectedSlotTag()) : nullptr;

    if (ItemInfo_Equip)
    {
        ItemInfo_Equip->SetItem(SlotItem, SlotItem ? EquipmentViewModel->GetCategoryText(SlotItem) : FText::GetEmpty());
        ItemInfo_Equip->SetVisibility(SlotItem ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (Btn_ItemInfo)
    {
        const bool bHasPages = ItemInfo_Equip && ItemInfo_Equip->GetPageCount() > 1;
        Btn_ItemInfo->SetVisibility(bHasPages ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetEquipment::HandleItemInfoClicked()
{
    if (ItemInfo_Equip)
    {
        ItemInfo_Equip->NextPage();
    }
}
#pragma endregion

void UROPWidgetEquipment::HandleBackClicked()
{
    RequestClose();
}// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetEquipment.h"
