// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelInventorySection.h"
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

void UROPViewModelInventorySection::Initialize(const FGameplayTag& InSectionTag, const FText& InTitle, EROPInventoryEntryType InEntryType)
{
    SectionTag = InSectionTag;
    Title = InTitle;
    EntryType = InEntryType;
}

void UROPViewModelInventorySection::SetItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>&& NewItems)
{
    NewItems.RemoveAll([](const TObjectPtr<UROPViewModelInventoryItem>& Item) { return Item == nullptr; });
    SortItems(NewItems);

    /* 구성원과 순서가 같으면 알리지 않는다 (TileView가 칸을 다시 만들지 않게) */
    if (Items == NewItems)
    {
        return;
    }

    Items = MoveTemp(NewItems);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Items);
}

void UROPViewModelInventorySection::SortItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>& InOutItems)
{
    InOutItems.Sort([](const UROPViewModelInventoryItem& A, const UROPViewModelInventoryItem& B)
        {
            if (A.GetSortOrder() != B.GetSortOrder())
            {
                return A.GetSortOrder() < B.GetSortOrder();
            }

            const int32 NameCompare = A.GetItemId().PrimaryAssetName.Compare(B.GetItemId().PrimaryAssetName);
            if (NameCompare != 0)
            {
                return NameCompare < 0;
            }

            return A.GetEntryId() < B.GetEntryId();
        });
}