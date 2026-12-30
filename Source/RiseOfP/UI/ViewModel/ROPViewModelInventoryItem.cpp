// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelInventoryItem.h"
#include "Item/Data/ROPItemData.h"
#include "Item/Defines/ROPItemStructs.h"
#include "Item/Inventory/ROPInventoryContainer.h"

#include "GlobalDefines/ROPGameplayTags.h"

void UROPViewModelInventoryItem::InitializeFromEntry(const FROPInventoryEntry& Entry)
{
    if (!EntryId.IsValid())
    {
        EntryId = Entry.EntryId;
        ItemId = Entry.ItemId;
    }
    
    SetFromEntry(Entry);
}

void UROPViewModelInventoryItem::SetFromEntry(const FROPInventoryEntry& Entry)
{
    // 넘어온 Entry값이 ViewModel이 가리키는 Entry와 일치하는지 검사
    if (!ensureMsgf(Entry.EntryId == EntryId, TEXT("SetFromEntry : 다른 항목의 값입니다 (%s != %s)"),
        *Entry.EntryId.ToString(), *EntryId.ToString()))
    {
        return;
    }

    SetQuantity(Entry.Quantity);
    SetStorageQuantity(Entry.StorageQuantity);
    SetEquippedSlotTag(Entry.EquippedSlotTag);
}

void UROPViewModelInventoryItem::SetItemData(const UROPItemData* ItemData)
{
    /* 등록되지 않은 ItemId면 RequestItemData가 null로 콜백한다 → 칸은 남고 정적 정보만 비어 있다 */
    if (!ItemData)
    {
        return;
    }
    
    const FROPItemProperty_WeaponInfo* Weapon = ItemData->GetItemProperty<FROPItemProperty_WeaponInfo>();
    WeaponInfo = Weapon ? *Weapon : FROPItemProperty_WeaponInfo();
    SetIsWeapon(Weapon != nullptr);
    const FROPItemProperty_LegionArm* LegionArm = ItemData->GetItemProperty<FROPItemProperty_LegionArm>();
    LegionArmInfo = LegionArm ? *LegionArm : FROPItemProperty_LegionArm();
    bIsLegionArm = LegionArm != nullptr;
    const FROPItemProperty_Equippable* Equippable = ItemData->GetItemProperty<FROPItemProperty_Equippable>();
    AllowedEquipmentSlots = Equippable ? Equippable->AllowedEquipmentSlots : FGameplayTagContainer();
    
    const FROPItemProperty_SlotItem* SlotItem = ItemData->GetItemProperty<FROPItemProperty_SlotItem>();
    bIsInstantUse = SlotItem && SlotItem->UseMode == EROPItemUseMode::Instant;
    
    const FROPItemBasicInfo& Info = ItemData->GetBasicInfo();
    
    SetItemName(Info.ItemName);
    SetItemDescription(Info.Description);
    SetItemLoreText(Info.LoreText);
    SetIcon(Info.Icon);
    SetCategoryTag(Info.ItemCategory);
    SetSortOrder(Info.SortOrder);
    SetStackType(Info.StackType);
    SetMaxStackCount(FMath::Max(1, Info.MaxStackCount));
    
    /* 효과 줄 : BuffInfo 속성이 있는 아이템만 */
    const FROPItemProperty_BuffInfo* BuffInfo = ItemData->GetItemProperty<FROPItemProperty_BuffInfo>();
    SetBuffDescription(BuffInfo ? BuffInfo->Description : FText::GetEmpty());
    SetBuffIcon(BuffInfo ? BuffInfo->Icon : TSoftObjectPtr<UTexture2D>());

    /* 값을 모두 채운 뒤에 알린다 (받는 쪽이 이 시점에 SortOrder 등을 읽는다) */
    SetbIsDataLoaded(true);
}

void UROPViewModelInventoryItem::SetIsNew(bool bNewValue)
{
    // Property값이 바뀌면 해당 변수를 바뀐 값으로 설정
    UE_MVVM_SET_PROPERTY_VALUE(bIsNew, bNewValue);
}

bool UROPViewModelInventoryItem::IsBasicItem() const
{
    return CategoryTag.MatchesTag(ROPGameplayTags::Item_Categories_Consumable_Basic);
}

#pragma region Setters
void UROPViewModelInventoryItem::SetQuantity(int32 NewValue)
{
    // Model의 값이 변해서 변한 값을 적용하고 Notify가 들어오면 View에 전달
    if (UE_MVVM_SET_PROPERTY_VALUE(Quantity, NewValue))
    {
        // 변한 값을 이용해서 계산하는 다른 부분에 값이 변했음을 전달
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsDepleted);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsBagFull);
    }
}

void UROPViewModelInventoryItem::SetStorageQuantity(int32 NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(StorageQuantity, NewValue);
}

void UROPViewModelInventoryItem::SetEquippedSlotTag(FGameplayTag NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(EquippedSlotTag, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsEquipped);
    }
}

void UROPViewModelInventoryItem::SetIsWeapon(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsWeapon, bNewValue);
}

void UROPViewModelInventoryItem::SetItemName(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(ItemName, NewValue);
}

void UROPViewModelInventoryItem::SetItemDescription(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(ItemDescription, NewValue);
}

void UROPViewModelInventoryItem::SetItemLoreText(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(ItemLoreText, NewValue);
}

void UROPViewModelInventoryItem::SetBuffDescription(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(BuffDescription, NewValue);
}

void UROPViewModelInventoryItem::SetBuffIcon(const TSoftObjectPtr<UTexture2D>& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(BuffIcon, NewValue);
}

void UROPViewModelInventoryItem::SetIcon(const TSoftObjectPtr<UTexture2D>& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(Icon, NewValue);
}

void UROPViewModelInventoryItem::SetCategoryTag(FGameplayTag NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(CategoryTag, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsBasicItem);
    }
}

void UROPViewModelInventoryItem::SetSortOrder(int32 NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(SortOrder, NewValue);
}

void UROPViewModelInventoryItem::SetStackType(EROPItemStackType NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(StackType, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(ShouldShowQuantity);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsBagFull);
    }
}

void UROPViewModelInventoryItem::SetMaxStackCount(int32 NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxStackCount, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsBagFull);
    }
}

void UROPViewModelInventoryItem::SetbIsDataLoaded(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsDataLoaded, bNewValue);
}
#pragma endregion 