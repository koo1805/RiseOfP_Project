#include "ROPViewModelActiveWeapon.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

void UROPViewModelActiveWeapon::Initialize(UROPViewModelInventory* InInventoryViewModel)
{
    Deinitialize();

    InventoryViewModel = InInventoryViewModel;
    if (InInventoryViewModel)
    {
        EquipmentStateChangedHandle = InInventoryViewModel->OnEquipmentStateChanged.AddUObject(this, &ThisClass::HandleEquipmentStateChanged);
    }

    HandleEquipmentStateChanged();
}

void UROPViewModelActiveWeapon::Deinitialize()
{
    if (UROPViewModelInventory* Inventory = InventoryViewModel.Get())
    {
        Inventory->OnEquipmentStateChanged.Remove(EquipmentStateChangedHandle);
    }
    InventoryViewModel.Reset();
    EquipmentStateChangedHandle.Reset();

    HandleEquipmentStateChanged();
}

void UROPViewModelActiveWeapon::HandleEquipmentStateChanged()
{
    const UROPViewModelInventory* Inventory = InventoryViewModel.Get();
    RebindInventory(Inventory ? Inventory->GetBoundInventory() : nullptr);

    RefreshIcon();
    RefreshDurability();
}

void UROPViewModelActiveWeapon::HandleItemDurabilityChanged(const FROPInventoryEntry& Entry)
{
    RefreshDurability();
}

void UROPViewModelActiveWeapon::RebindInventory(UROPInventoryManagerComponent* NewInventory)
{
    UROPInventoryManagerComponent* OldInventory = BoundInventory.Get();
    if (OldInventory == NewInventory)
    {
        return;
    }

    if (OldInventory)
    {
        OldInventory->OnItemDurabilityChanged.Remove(DurabilityChangedHandle);
    }
    DurabilityChangedHandle.Reset();

    BoundInventory = NewInventory;
    if (NewInventory)
    {
        DurabilityChangedHandle = NewInventory->OnItemDurabilityChanged.AddUObject(this, &ThisClass::HandleItemDurabilityChanged);
    }
}

void UROPViewModelActiveWeapon::RefreshIcon()
{
    FROPActiveWeaponIcon NewIcon;

    const UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    if (Inventory && InventoryViewModel.IsValid())
    {
        NewIcon.SlotTag = Inventory->GetActiveSlot(ROPGameplayTags::Item_EquipmentSlots_Weapons);

        /* 포인터는 이 안에서만 쓰고 EntryId로 캐시를 찾는다 */
        const FROPInventoryEntry* Entry = Inventory->GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons);
        NewIcon.bHasWeapon = Entry != nullptr;

        /* 아이템 데이터 로드 전이면 그림이 비어 있다. 로드되면 장착 상태 알림이 다시 온다 */
        if (const UROPViewModelInventoryItem* Item = Entry ? InventoryViewModel->FindItem(Entry->EntryId) : nullptr)
        {
            NewIcon.Icon = Item->GetIcon();
            if (const FROPItemProperty_WeaponInfo* WeaponInfo = Item->GetWeaponInfo())
            {
                NewIcon.bSeparateParts = WeaponInfo->bSeparatePartIcons;
                NewIcon.BladeIcon = WeaponInfo->BladeIcon;
                NewIcon.HandleIcon = WeaponInfo->HandleIcon;
            }
        }
    }

    UE_MVVM_SET_PROPERTY_VALUE(WeaponIcon, NewIcon);
}

void UROPViewModelActiveWeapon::RefreshDurability()
{
    FROPActiveWeaponDurability NewDurability;

    const UROPInventoryManagerComponent* Inventory = BoundInventory.Get();
    if (const FROPInventoryEntry* Entry = Inventory ? Inventory->GetActiveEntry(ROPGameplayTags::Item_EquipmentSlots_Weapons) : nullptr)
    {
        NewDurability.EntryId = Entry->EntryId;

        FROPDurabilityInfo Info;
        if (Inventory->GetDurability(*Entry, Info))
        {
            NewDurability.bHasDurability = true;
            NewDurability.Ratio = Info.GetRatio();
            NewDurability.Stage = Info.Stage;
        }
    }

    UE_MVVM_SET_PROPERTY_VALUE(Durability, NewDurability);
}
