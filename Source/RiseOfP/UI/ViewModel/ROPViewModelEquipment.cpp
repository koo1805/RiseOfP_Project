#include "ROPViewModelEquipment.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>
#include <UI/ViewModel/ROPViewModelInventorySection.h>

#pragma region [Owner]
void UROPViewModelEquipment::Initialize(UROPViewModelInventory* InInventoryViewModel)
{
    Deinitialize();

    InventoryViewModel = InInventoryViewModel;
    if (InInventoryViewModel)
    {
        EquipmentStateChangedHandle = InInventoryViewModel->OnEquipmentStateChanged.AddUObject(this, &ThisClass::Refresh);
    }

    Refresh();
}

void UROPViewModelEquipment::Deinitialize()
{
    if (UROPViewModelInventory* Inventory = InventoryViewModel.Get())
    {
        Inventory->OnEquipmentStateChanged.Remove(EquipmentStateChangedHandle);
    }
    InventoryViewModel.Reset();
    EquipmentStateChangedHandle.Reset();

    Refresh();
}
#pragma endregion

#pragma region [View]
void UROPViewModelEquipment::SelectSlot(FGameplayTag SlotTag)
{
    const FGameplayTag NewSlotTag = HasSlot(SlotTag) ? SlotTag : FGameplayTag();
    if (NewSlotTag == SelectedSlotTag)
    {
        return;
    }

    SetSelectedSlotTag(NewSlotTag);

    if (bIsSelectingItem)
    {
        if (NewSlotTag.IsValid())
        {
            /* 새 슬롯의 장착 아이템부터 고르도록 이전 선택은 버린다 */
            SetSelectedCandidate(nullptr);
            RefreshCandidates();
        }
        else
        {
            EndSelectItem();
        }
    }
}

FGameplayTag UROPViewModelEquipment::ConsumeStartSlot()
{
    const FGameplayTag Result = StartSlotTag;
    StartSlotTag = FGameplayTag();
    return Result;
}

void UROPViewModelEquipment::BeginSelectItem()
{
    if (!SelectedSlotTag.IsValid() || bIsSelectingItem)
    {
        return;
    }

    /* 목록을 채운 뒤에 알린다 (View가 화면을 바꿀 때 후보가 준비돼 있게) */
    RefreshCandidates();
    SetIsSelectingItem(true);
}

void UROPViewModelEquipment::EndSelectItem()
{
    SetIsSelectingItem(false);
    SetSelectedCandidate(nullptr);
    SetCandidates({});
}

void UROPViewModelEquipment::SelectCandidate(UROPViewModelInventoryItem* Item)
{
    if (!Item || !Candidates.Contains(Item))
    {
        return;
    }

    Item->SetIsNew(false);
    SetSelectedCandidate(Item);
}

bool UROPViewModelEquipment::RequestEquipCandidate()
{
    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    UROPInventoryManagerComponent* Inventory = InventoryVM ? InventoryVM->GetBoundInventory() : nullptr;
    if (!Inventory || !SelectedSlotTag.IsValid() || !SelectedCandidate)
    {
        return false;
    }

    /* 호스트에서는 요청 안에서 바로 Refresh가 불려 선택이 바뀔 수 있으므로 값을 먼저 복사한다 */
    const FGuid EntryId = SelectedCandidate->GetEntryId();
    const FGameplayTag TargetSlotTag = SelectedSlotTag;
    const FGameplayTag CurrentSlotTag = SelectedCandidate->GetEquippedSlotTag();

    /* 장착할 수 없는데 해제만 되는 일이 없게 먼저 검사한다 */
    if (!SelectedCandidate->CanEquipTo(TargetSlotTag) || CurrentSlotTag == TargetSlotTag)
    {
        return false;
    }
    
    Inventory->RequestEquipItem(EntryId, TargetSlotTag);
    return true;
}


void UROPViewModelEquipment::RequestUnequipSelectedSlot()
{
    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    UROPInventoryManagerComponent* Inventory = InventoryVM ? InventoryVM->GetBoundInventory() : nullptr;
    if (!Inventory || !CanUnequipSelectedSlot())
    {
        return;
    }

    const FGameplayTag SlotTag = SelectedSlotTag;
    Inventory->RequestUnequipItem(SlotTag);
}
#pragma endregion

#pragma region Getters
bool UROPViewModelEquipment::HasSlot(const FGameplayTag& SlotTag) const
{
    return SlotTag.IsValid() && Slots.ContainsByPredicate([&SlotTag](const FROPEquipmentSlotInfo& Info)
    {
        return Info.SlotTag == SlotTag;
    });
}

UROPViewModelInventoryItem* UROPViewModelEquipment::GetSlotItem(const FGameplayTag& SlotTag) const
{
    const FROPEquipmentSlotInfo* Found = Slots.FindByPredicate([&SlotTag](const FROPEquipmentSlotInfo& Info)
    {
        return Info.SlotTag == SlotTag;
    });
    return Found ? Found->Item.Get() : nullptr;
}

bool UROPViewModelEquipment::CanUnequipSelectedSlot() const
{
    return GetSlotItem(SelectedSlotTag) && UROPInventoryManagerComponent::CanUnequipSlot(SelectedSlotTag);
}

FText UROPViewModelEquipment::GetCategoryText(const UROPViewModelInventoryItem* Item) const
{
    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    return InventoryVM ? InventoryVM->GetSectionTitleOf(Item) : FText::GetEmpty();
}

int32 UROPViewModelEquipment::GetSectionOrder(const UROPViewModelInventoryItem* Item) const
{
    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    return InventoryVM ? InventoryVM->GetSectionOrderOf(Item) : MAX_int32;
}
#pragma endregion

#pragma region [Internal]
void UROPViewModelEquipment::Refresh()
{
    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    const UROPInventoryManagerComponent* Inventory = InventoryVM ? InventoryVM->GetBoundInventory() : nullptr;

    TArray<FROPEquipmentSlotInfo> NewSlots;
    if (Inventory)
    {
        /* 장비 창에 보일 슬롯 묶음 (배열 순서 = Slots 순서) */
        const FGameplayTag GroupTags[] =
        {
            ROPGameplayTags::Item_EquipmentSlots_Weapons,
            ROPGameplayTags::Item_EquipmentSlots_LegionArm,
            ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots,
            ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots,
            ROPGameplayTags::Item_EquipmentSlots_Costume_Head,
            ROPGameplayTags::Item_EquipmentSlots_Costume_Eyewear,
            ROPGameplayTags::Item_EquipmentSlots_Costume_Body,
        };

        for (const FGameplayTag& GroupTag : GroupTags)
        {
            TArray<FGameplayTag> SlotTags;
            Inventory->GetGroupSlots(GroupTag, SlotTags);

            for (const FGameplayTag& SlotTag : SlotTags)
            {
                const FROPInventoryEntry* Entry = Inventory->GetEquippedEntry(SlotTag);

                FROPEquipmentSlotInfo& Info = NewSlots.AddDefaulted_GetRef();
                Info.SlotTag = SlotTag;
                Info.Item = Entry ? InventoryVM->FindItem(Entry->EntryId) : nullptr;
            }
        }
    }
    SetSlots(MoveTemp(NewSlots));

    /* 선택한 슬롯이 없어졌으면 (인벤토리 연결 해제 등) 처음 상태로 */
    if (SelectedSlotTag.IsValid() && !HasSlot(SelectedSlotTag))
    {
        EndSelectItem();
        SetSelectedSlotTag(FGameplayTag());
    }
    else if (bIsSelectingItem)
    {
        RefreshCandidates();
    }
}

void UROPViewModelEquipment::RefreshCandidates()
{
    TArray<TObjectPtr<UROPViewModelInventoryItem>> NewItems;

    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    if (InventoryVM && SelectedSlotTag.IsValid())
    {
        InventoryVM->GetAllItems(NewItems);

        const FGameplayTag SlotTag = SelectedSlotTag;
        NewItems.RemoveAll([&SlotTag](const TObjectPtr<UROPViewModelInventoryItem>& Item)
        {
            /* 다 쓴 일반 소모품은 인벤토리 창과 같이 목록에서 숨긴다 (장착 칸에는 흐리게 0으로 남는다) */
            return !Item || !Item->CanEquipTo(SlotTag) || !Item->ShouldShowInInventory();
        });
        UROPViewModelInventorySection::SortItems(NewItems);

        /* 섹션 순서로 모은다. 섹션 안에서는 위의 정렬 순서를 유지한다 */
        NewItems.StableSort([InventoryVM](const UROPViewModelInventoryItem& A, const UROPViewModelInventoryItem& B)
        {
            return InventoryVM->GetSectionOrderOf(&A) < InventoryVM->GetSectionOrderOf(&B);
        });
    }
    SetCandidates(MoveTemp(NewItems));

    /* 고르던 아이템이 남아 있으면 유지, 없으면 장착 중인 아이템 → 첫 아이템 */
    if (SelectedCandidate && Candidates.Contains(SelectedCandidate))
    {
        return;
    }

    UROPViewModelInventoryItem* EquippedItem = GetSlotItem(SelectedSlotTag);
    if (EquippedItem && Candidates.Contains(EquippedItem))
    {
        SetSelectedCandidate(EquippedItem);
    }
    else
    {
        SetSelectedCandidate(Candidates.IsEmpty() ? nullptr : Candidates[0].Get());
    }
}

void UROPViewModelEquipment::SetSlots(TArray<FROPEquipmentSlotInfo>&& NewSlots)
{
    if (Slots == NewSlots)
    {
        return;
    }

    Slots = MoveTemp(NewSlots);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Slots);
}

void UROPViewModelEquipment::SetSelectedSlotTag(FGameplayTag NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(SelectedSlotTag, NewValue);
}

void UROPViewModelEquipment::SetIsSelectingItem(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsSelectingItem, bNewValue);
}

void UROPViewModelEquipment::SetCandidates(TArray<TObjectPtr<UROPViewModelInventoryItem>>&& NewItems)
{
    if (Candidates == NewItems)
    {
        return;
    }

    Candidates = MoveTemp(NewItems);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Candidates);
}

void UROPViewModelEquipment::SetSelectedCandidate(UROPViewModelInventoryItem* NewItem)
{
    UE_MVVM_SET_PROPERTY_VALUE(SelectedCandidate, NewItem);
}
#pragma endregion