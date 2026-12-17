#include "ROPViewModelQuickSlotBeltGroup.h"
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

namespace ROPQuickSlotBelt
{
    static UROPViewModelInventoryItem* FindSlotItem(const UROPInventoryManagerComponent& Inventory, const UROPViewModelInventory& InventoryViewModel, const FGameplayTag& SlotTag)
    {
        /* 포인터는 이 안에서만 쓰고 EntryId로 캐시를 찾는다 */
        const FROPInventoryEntry* Entry = Inventory.GetEquippedEntry(SlotTag);
        return Entry ? InventoryViewModel.FindItem(Entry->EntryId) : nullptr;
    }
}

void UROPViewModelQuickSlotBeltGroup::Refresh(const UROPInventoryManagerComponent* Inventory, const UROPViewModelInventory* InventoryViewModel)
{
    if (!Inventory || !InventoryViewModel)
    {
        SetIsSelected(false);
        SetMainItem(nullptr);
        SetPreviewItems({});
        return;
    }

    SetIsSelected(Inventory->GetSelectedQuickSlotGroup().MatchesTagExact(GroupTag));

    TArray<FGameplayTag> Slots;
    Inventory->GetGroupSlots(GroupTag, Slots);

    const FGameplayTag ActiveSlot = Inventory->GetActiveSlot(GroupTag);
    const int32 ActiveIndex = Slots.IndexOfByPredicate([&ActiveSlot](const FGameplayTag& SlotTag)
    {
        return SlotTag.MatchesTagExact(ActiveSlot);
    });

    SetMainItem(ActiveIndex != INDEX_NONE ? ROPQuickSlotBelt::FindSlotItem(*Inventory, *InventoryViewModel, Slots[ActiveIndex]) : nullptr);

    /* 활성 슬롯 다음부터 한 바퀴 (전환 순서와 같다). 활성 슬롯이 없으면 처음부터 */
    TArray<TObjectPtr<UROPViewModelInventoryItem>> Previews;
    const int32 Num = Slots.Num();
    const int32 Base = (ActiveIndex == INDEX_NONE) ? -1 : ActiveIndex;
    for (int32 Offset = 1; Offset <= Num; ++Offset)
    {
        const int32 Index = (Base + Offset) % Num;
        if (Index == ActiveIndex)
        {
            continue;
        }

        if (UROPViewModelInventoryItem* Item = ROPQuickSlotBelt::FindSlotItem(*Inventory, *InventoryViewModel, Slots[Index]))
        {
            Previews.Add(Item);
        }
    }
    SetPreviewItems(MoveTemp(Previews));
}

void UROPViewModelQuickSlotBeltGroup::SetIsSelected(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsSelected, bNewValue);
}

void UROPViewModelQuickSlotBeltGroup::SetMainItem(UROPViewModelInventoryItem* NewItem)
{
    UE_MVVM_SET_PROPERTY_VALUE(MainItem, NewItem);
}

void UROPViewModelQuickSlotBeltGroup::SetPreviewItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>&& NewItems)
{
    if (PreviewItems == NewItems)
    {
        return;
    }

    PreviewItems = MoveTemp(NewItems);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(PreviewItems);
}