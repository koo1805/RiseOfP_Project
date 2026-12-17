#include "ROPViewModelQuickSlot.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelQuickSlotBeltGroup.h>

void UROPViewModelQuickSlot::Initialize(UROPViewModelInventory* InInventoryViewModel)
{
    Deinitialize();

    if (!UpperBelt)
    {
        UpperBelt = NewObject<UROPViewModelQuickSlotBeltGroup>(this);
        UpperBelt->Initialize(ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots);
    }
    if (!LowerBelt)
    {
        LowerBelt = NewObject<UROPViewModelQuickSlotBeltGroup>(this);
        LowerBelt->Initialize(ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots);
    }

    InventoryViewModel = InInventoryViewModel;
    if (InInventoryViewModel)
    {
        EquipmentStateChangedHandle = InInventoryViewModel->OnEquipmentStateChanged.AddUObject(this, &ThisClass::RefreshBelts);
    }

    RefreshBelts();
}

void UROPViewModelQuickSlot::Deinitialize()
{
    if (UROPViewModelInventory* Inventory = InventoryViewModel.Get())
    {
        Inventory->OnEquipmentStateChanged.Remove(EquipmentStateChangedHandle);
    }
    InventoryViewModel.Reset();
    EquipmentStateChangedHandle.Reset();

    RefreshBelts();
}

void UROPViewModelQuickSlot::RefreshBelts()
{
    const UROPViewModelInventory* Inventory = InventoryViewModel.Get();
    const UROPInventoryManagerComponent* Component = Inventory ? Inventory->GetBoundInventory() : nullptr;

    for (UROPViewModelQuickSlotBeltGroup* Belt : { UpperBelt.Get(), LowerBelt.Get() })
    {
        if (Belt)
        {
            Belt->Refresh(Component, Inventory);
        }
    }
}