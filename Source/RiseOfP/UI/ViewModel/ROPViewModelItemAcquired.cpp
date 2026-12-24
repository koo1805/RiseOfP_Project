// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPViewModelItemAcquired.h"
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Item/Data/ROPItemData.h>
#include <Item/Subsystem/ROPItemSubsystem.h>

void UROPViewModelItemAcquired::BindInventory(UROPInventoryManagerComponent* InInventory)
{
    if (InInventory && BoundInventory.Get() == InInventory)
    {
        return;
    }

    UnbindInventory();

    if (InInventory)
    {
        BoundInventory = InInventory;
        ItemsAcquiredHandle = InInventory->OnItemsAcquired.AddUObject(this, &ThisClass::HandleItemsAcquired);
    }
}

void UROPViewModelItemAcquired::UnbindInventory()
{
    if (UROPInventoryManagerComponent* Inventory = BoundInventory.Get())
    {
        Inventory->OnItemsAcquired.Remove(ItemsAcquiredHandle);
    }
    BoundInventory.Reset();
    ItemsAcquiredHandle.Reset();
}

void UROPViewModelItemAcquired::HandleItemsAcquired(const TArray<FROPDropItem>& AcquiredItems)
{
    UROPItemSubsystem* ItemSubsystem = UROPItemSubsystem::Get(BoundInventory.Get());
    if (!ItemSubsystem)
    {
        return;
    }

    for (const FROPDropItem& Item : AcquiredItems)
    {
        /* 이미 로드돼 있으면 바로 콜백된다 */
        ItemSubsystem->RequestItemData(Item.ItemId,
            FROPOnItemDataLoaded::CreateUObject(this, &ThisClass::HandleItemDataLoaded, Item.Quantity));
    }
}

void UROPViewModelItemAcquired::HandleItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, int32 Quantity)
{
    /* 로드 실패 로그는 서브시스템이 남긴다 */
    if (!ItemData)
    {
        return;
    }

    FROPAcquiredItemInfo Info;
    Info.ItemName = ItemData->GetBasicInfo().ItemName;
    Info.Icon = ItemData->GetBasicInfo().Icon;
    Info.Quantity = Quantity;
    Info.bIsWeapon = ItemData->GetItemProperty<FROPItemProperty_WeaponInfo>() != nullptr;

    OnItemAcquired.Broadcast(Info);
}