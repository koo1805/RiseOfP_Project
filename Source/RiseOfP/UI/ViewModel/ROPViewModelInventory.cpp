// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelInventory.h"
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Item/Subsystem/ROPItemSubsystem.h>
#include <UI/Data/ROPInventoryUILayoutData.h>
#include <UI/ViewModel/ROPViewModelInventorySection.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

#pragma region [Owner]
void UROPViewModelInventory::SetLayout(const UROPInventoryUILayoutData* InLayout)
{
    Layout = InLayout;

    Tabs.Reset();
    TabSections.Reset();

    if (Layout)
    {
        for (const FROPInventoryUITabLayout& TabLayout : Layout->Tabs)
        {
            FROPInventoryTabInfo& TabInfo = Tabs.AddDefaulted_GetRef();
            TabInfo.CategoryTag = TabLayout.CategoryTag;
            TabInfo.Label = TabLayout.Label;
            TabInfo.Icon = TabLayout.Icon;

            /* 레이아웃 섹션 순서대로 + 마지막에 Fallback */
            FROPInventoryTabSections& SectionSet = TabSections.AddDefaulted_GetRef();
            for (const FROPInventoryUISectionLayout& SectionLayout : TabLayout.Sections)
            {
                UROPViewModelInventorySection* Section = NewObject<UROPViewModelInventorySection>(this);
                Section->Initialize(SectionLayout.CategoryTag, SectionLayout.Title, SectionLayout.EntryType);
                SectionSet.Sections.Add(Section);
            }

            UROPViewModelInventorySection* Fallback = NewObject<UROPViewModelInventorySection>(this);
            Fallback->Initialize(FGameplayTag(), Layout->FallbackSectionTitle, EROPInventoryEntryType::Small);
            SectionSet.Sections.Add(Fallback);
        }
    }
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Tabs);

    SetSelectedTabIndex(Tabs.IsEmpty() ? INDEX_NONE : 0);
    if (HasView())
    {
        RebuildSections();
        SelectVisibleItemAt(0);
    }
}

void UROPViewModelInventory::BindInventory(UROPInventoryManagerComponent* InInventory)
{
    if (BoundInventory.Get() == InInventory)
    {
        return;
    }

    UnbindInventory();

    if (!InInventory)
    {
        return;
    }

    BoundInventory = InInventory;
    EntryAddedHandle = InInventory->OnInventoryEntryAdded.AddUObject(this, &ThisClass::HandleEntryAdded);
    EntryRemovedHandle = InInventory->OnInventoryEntryRemoved.AddUObject(this, &ThisClass::HandleEntryRemoved);
    EntryChangedHandle = InInventory->OnInventoryEntryChanged.AddUObject(this, &ThisClass::HandleEntryChanged);
    ActiveSlotChangedHandle = InInventory->OnActiveSlotChanged.AddUObject(this, &ThisClass::HandleActiveSlotChanged);

    /* 이미 가진 항목은 새 아이템 표시 없이 만든다 */
    for (const FROPInventoryEntry& Entry : InInventory->GetEntries())
    {
        CreateItem(Entry, false);
    }

    if (HasView())
    {
        RebuildSections();
        SelectVisibleItemAt(0);
    }
    
    OnEquipmentStateChanged.Broadcast();

}

void UROPViewModelInventory::UnbindInventory()
{
    if (UROPInventoryManagerComponent* Inventory = BoundInventory.Get())
    {
        Inventory->OnInventoryEntryAdded.Remove(EntryAddedHandle);
        Inventory->OnInventoryEntryRemoved.Remove(EntryRemovedHandle);
        Inventory->OnInventoryEntryChanged.Remove(EntryChangedHandle);
        Inventory->OnActiveSlotChanged.Remove(ActiveSlotChangedHandle);
    }
    BoundInventory.Reset();
    EntryAddedHandle.Reset();
    EntryRemovedHandle.Reset();
    EntryChangedHandle.Reset();
    ActiveSlotChangedHandle.Reset();

    /* 섹션이 옛 아이템을 붙잡고 있지 않게 비운다 */
    for (FROPInventoryTabSections& SectionSet : TabSections)
    {
        for (UROPViewModelInventorySection* Section : SectionSet.Sections)
        {
            Section->SetItems({});
        }
    }

    SetSelectedItem(nullptr);
    SetSections({});
    ItemCache.Reset();
    OnEquipmentStateChanged.Broadcast();

}
#pragma endregion

#pragma region [View]
void UROPViewModelInventory::AddView()
{
    if (++ViewCount != 1)
    {
        return;
    }

    /* 창이 열릴 때 : 첫 탭, 첫 아이템부터 */
    SetSelectedTabIndex(Tabs.IsEmpty() ? INDEX_NONE : 0);
    RebuildSections();
    SelectVisibleItemAt(0);
}

void UROPViewModelInventory::RemoveView()
{
    ViewCount = FMath::Max(0, ViewCount - 1);
}

void UROPViewModelInventory::SelectTab(int32 TabIndex)
{
    if (!Tabs.IsValidIndex(TabIndex) || TabIndex == SelectedTabIndex)
    {
        return;
    }

    SetSelectedTabIndex(TabIndex);
    if (HasView())
    {
        RebuildSections();
        SelectVisibleItemAt(0);
    }
}

void UROPViewModelInventory::MoveTab(int32 Delta)
{
    const int32 TabCount = Tabs.Num();
    if (TabCount <= 1)
    {
        return;
    }

    /* 음수 나머지를 0 이상으로 (UROPViewModelTravel::MoveChapter와 같음) */
    const int32 Remainder = (SelectedTabIndex + Delta) % TabCount;
    SelectTab((Remainder + TabCount) % TabCount);
}

void UROPViewModelInventory::SelectItem(UROPViewModelInventoryItem* Item)
{
    if (Item && FindItem(Item->GetEntryId()) != Item)
    {
        return;
    }

    /* 사용자가 고른 칸만 새 아이템 표시를 끈다 (자동 선택은 끄지 않는다) */
    if (Item)
    {
        Item->SetIsNew(false);
    }

    SetSelectedItem(Item);
}

void UROPViewModelInventory::RequestEquip(FGameplayTag SlotTag)
{
    UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    if (!Inventory || !SelectedItem || !SlotTag.IsValid())
    {
        return;
    }

    Inventory->RequestEquipItem(SelectedItem->GetEntryId(), SlotTag);
}

void UROPViewModelInventory::RequestUnequip()
{
    UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    if (!Inventory || !SelectedItem || !SelectedItem->IsEquipped())
    {
        return;
    }

    Inventory->RequestUnequipItem(SelectedItem->GetEquippedSlotTag());
}

void UROPViewModelInventory::RequestUse()
{
    if (!SelectedItem || !SelectedItem->CanUseFromMenu())
    {
        return;
    }

    /* 처리 도중 창이 닫히고 선택이 바뀔 수 있으므로 값을 복사해 넘긴다 */
    const FGuid EntryId = SelectedItem->GetEntryId();
    OnUseItemRequested.Broadcast(EntryId);
}
#pragma endregion

bool UROPViewModelInventory::ShouldShowQuantityCounter() const
{
    return SelectedItem && SelectedItem->ShouldShowQuantity();
}

UROPViewModelInventoryItem* UROPViewModelInventory::FindItem(const FGuid& EntryId) const
{
    const TObjectPtr<UROPViewModelInventoryItem>* Found = ItemCache.Find(EntryId);
    return Found ? Found->Get() : nullptr;
}

void UROPViewModelInventory::GetAllItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>& OutItems) const
{
    ItemCache.GenerateValueArray(OutItems);
}

FText UROPViewModelInventory::GetSectionTitleOf(const UROPViewModelInventoryItem* Item) const
{
    const int32 TabIndex = GetTabIndexOf(Item);
    if (TabIndex == INDEX_NONE)
    {
        return FText::GetEmpty();
    }

    const int32 SectionIndex = Layout->FindSectionIndex(TabIndex, Item->GetCategoryTag());
    return SectionIndex == INDEX_NONE ? Layout->FallbackSectionTitle : Layout->Tabs[TabIndex].Sections[SectionIndex].Title;
}

int32 UROPViewModelInventory::GetSectionOrderOf(const UROPViewModelInventoryItem* Item) const
{
    const int32 TabIndex = GetTabIndexOf(Item);
    if (TabIndex == INDEX_NONE)
    {
        return MAX_int32;
    }

    /* Fallback 섹션은 그 탭의 마지막 */
    constexpr int32 SectionsPerTab = 1000;
    const int32 SectionIndex = Layout->FindSectionIndex(TabIndex, Item->GetCategoryTag());
    return TabIndex * SectionsPerTab + (SectionIndex == INDEX_NONE ? SectionsPerTab - 1 : SectionIndex);
}

#pragma region [Inventory Events]
void UROPViewModelInventory::HandleEntryAdded(const FROPInventoryEntry& Entry)
{
    /* 데이터가 이미 로드돼 있으면 CreateItem 안의 콜백에서 다시 구성된다 */
    CreateItem(Entry, true);
    OnEquipmentStateChanged.Broadcast();
}

void UROPViewModelInventory::HandleEntryRemoved(const FROPInventoryEntry& Entry)
{
    TObjectPtr<UROPViewModelInventoryItem> Removed;
    if (!ItemCache.RemoveAndCopyValue(Entry.EntryId, Removed) || !Removed)
    {
        return;
    }

    const bool bWasSelected = (SelectedItem == Removed);
    const int32 PrevIndex = bWasSelected ? GetVisibleItems().IndexOfByKey(Removed.Get()) : INDEX_NONE;

    RebuildIfVisible(Removed);

    /* 지운 칸이 선택돼 있었으면 같은 자리(없으면 마지막) 칸을 선택 */
    if (bWasSelected)
    {
        if (HasView())
        {
            SelectVisibleItemAt(FMath::Max(0, PrevIndex));
        }
        else
        {
            SetSelectedItem(nullptr);
        }
    }
    
    OnEquipmentStateChanged.Broadcast();
}

void UROPViewModelInventory::HandleEntryChanged(const FROPInventoryEntry& Entry)
{
    /* 순서는 유지. 칸은 아이템 ViewModel의 알림으로 갱신된다 */
    if (UROPViewModelInventoryItem* Item = FindItem(Entry.EntryId))
    {
        const bool bWasShown = Item->ShouldShowInInventory();
        const bool bWasSelected = (SelectedItem == Item);
        const int32 PrevIndex = bWasSelected ? GetVisibleItems().IndexOfByKey(Item) : INDEX_NONE;

        Item->SetFromEntry(Entry);

        /* 다 써서 숨기거나, 다시 얻어 보여야 할 때만 목록을 다시 만든다 */
        const bool bIsShown = Item->ShouldShowInInventory();
        if (bWasShown != bIsShown)
        {
            if (bIsShown)
            {
                Item->SetIsNew(true);
            }

            RebuildIfVisible(Item);

            /* 숨긴 칸이 선택돼 있었으면 같은 자리(없으면 마지막) 칸을, 빈 탭에 다시 나타났으면 첫 칸을 선택 */
            if (HasView() && ((!bIsShown && bWasSelected) || (bIsShown && !SelectedItem)))
            {
                SelectVisibleItemAt(FMath::Max(0, PrevIndex));
            }
        }
    }

    OnEquipmentStateChanged.Broadcast();
}

void UROPViewModelInventory::HandleItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, FGuid EntryId)
{
    /* 로드 중에 항목이 지워졌으면 캐시에 없다 */
    UROPViewModelInventoryItem* Item = FindItem(EntryId);
    if (!Item)
    {
        return;
    }

    Item->SetItemData(ItemData);
    RebuildIfVisible(Item);

    /* 빈 탭을 보고 있다가 첫 아이템이 들어온 경우 */
    if (HasView() && !SelectedItem)
    {
        SelectVisibleItemAt(0);
    }
    
    /* 장착 가능한 슬롯은 데이터가 로드돼야 알 수 있다 (장비 창 후보 목록) */
    OnEquipmentStateChanged.Broadcast();
}

void UROPViewModelInventory::HandleActiveSlotChanged(const FGameplayTag& GroupTag, const FGameplayTag& PreviousSlotTag,
    const FGameplayTag& NewSlotTag)
{
    /* 무기 묶음 변경도 들어오지만 벨트 재계산 비용이 작아서 거르지 않는다 */
    OnEquipmentStateChanged.Broadcast();
}
#pragma endregion

#pragma region [Internal]
UROPViewModelInventoryItem* UROPViewModelInventory::CreateItem(const FROPInventoryEntry& Entry, bool bMarkNew)
{
    /* 이미 있으면 새로 만들지 않고 값만 갱신 (섹션·선택·퀵슬롯이 같은 객체를 계속 보게) */
    if (UROPViewModelInventoryItem* Existing = FindItem(Entry.EntryId))
    {
        Existing->SetFromEntry(Entry);
        return Existing;
    }
    
    UROPViewModelInventoryItem* Item = NewObject<UROPViewModelInventoryItem>(this);
    Item->InitializeFromEntry(Entry);
    Item->SetIsNew(bMarkNew);

    /* 콜백이 바로 불릴 수 있으므로 캐시에 먼저 넣는다 */
    ItemCache.Add(Entry.EntryId, Item);

    if (UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(BoundInventory.Get()))
    {
        ItemSubsystem->RequestItemData(Entry.ItemId,
            FROPOnItemDataLoaded::CreateUObject(this, &ThisClass::HandleItemDataLoaded, Entry.EntryId));
    }

    return Item;
}

void UROPViewModelInventory::RebuildSections()
{
    if (!Layout || !TabSections.IsValidIndex(SelectedTabIndex))
    {
        SetSections({});
        return;
    }

    const TArray<TObjectPtr<UROPViewModelInventorySection>>& SectionSet = TabSections[SelectedTabIndex].Sections;
    const int32 FallbackIndex = SectionSet.Num() - 1;

    /* 섹션별로 나눠 담는다 */
    TArray<TArray<TObjectPtr<UROPViewModelInventoryItem>>> Buckets;
    Buckets.SetNum(SectionSet.Num());

    for (const TPair<FGuid, TObjectPtr<UROPViewModelInventoryItem>>& Pair : ItemCache)
    {
        UROPViewModelInventoryItem* Item = Pair.Value;
        if (GetTabIndexOf(Item) != SelectedTabIndex || !Item->ShouldShowInInventory())
        {
            continue;
        }

        const int32 SectionIndex = Layout->FindSectionIndex(SelectedTabIndex, Item->GetCategoryTag());
        Buckets[SectionIndex == INDEX_NONE ? FallbackIndex : SectionIndex].Add(Item);
    }

    /* 섹션마다 정렬·변경 알림은 섹션이 한다. 아이템이 있는 섹션만 보인다 */
    TArray<TObjectPtr<UROPViewModelInventorySection>> NewSections;
    for (int32 Index = 0; Index < SectionSet.Num(); ++Index)
    {
        SectionSet[Index]->SetItems(MoveTemp(Buckets[Index]));
        if (!SectionSet[Index]->IsEmpty())
        {
            NewSections.Add(SectionSet[Index]);
        }
    }

    SetSections(MoveTemp(NewSections));
}

void UROPViewModelInventory::RebuildIfVisible(const UROPViewModelInventoryItem* Item)
{
    if (HasView() && GetTabIndexOf(Item) == SelectedTabIndex && SelectedTabIndex != INDEX_NONE)
    {
        RebuildSections();
    }
}

int32 UROPViewModelInventory::GetTabIndexOf(const UROPViewModelInventoryItem* Item) const
{
    if (!Layout || !Item || !Item->GetbIsDataLoaded())
    {
        return INDEX_NONE;
    }

    return Layout->FindTabIndex(Item->GetCategoryTag());
}

TArray<UROPViewModelInventoryItem*> UROPViewModelInventory::GetVisibleItems() const
{
    TArray<UROPViewModelInventoryItem*> Result;
    for (const UROPViewModelInventorySection* Section : Sections)
    {
        for (UROPViewModelInventoryItem* Item : Section->GetItems())
        {
            Result.Add(Item);
        }
    }
    return Result;
}

void UROPViewModelInventory::SelectVisibleItemAt(int32 Index)
{
    const TArray<UROPViewModelInventoryItem*> Visible = GetVisibleItems();
    SetSelectedItem(Visible.IsEmpty() ? nullptr : Visible[FMath::Clamp(Index, 0, Visible.Num() - 1)]);
}

void UROPViewModelInventory::SetSelectedTabIndex(int32 NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(SelectedTabIndex, NewValue);
}

void UROPViewModelInventory::SetSections(TArray<TObjectPtr<UROPViewModelInventorySection>>&& NewSections)
{
    if (Sections == NewSections)
    {
        return;
    }

    Sections = MoveTemp(NewSections);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Sections);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsEmpty);
}

void UROPViewModelInventory::SetSelectedItem(UROPViewModelInventoryItem* NewItem)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(SelectedItem, NewItem))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(ShouldShowQuantityCounter);
    }
}
#pragma endregion