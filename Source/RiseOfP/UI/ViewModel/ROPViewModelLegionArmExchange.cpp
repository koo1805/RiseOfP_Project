// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelLegionArmExchange.h"
#include <GlobalDefines/ROPGameplayTags.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <UI/ViewModel/ROPViewModelInventory.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>
#include <UI/ViewModel/ROPViewModelInventorySection.h>

#pragma region [Open / Close]
void UROPViewModelLegionArmExchange::OpenScreen(UROPViewModelInventory* InInventoryViewModel)
{
    UnbindInventory();

    InventoryViewModel = InInventoryViewModel;
    if (InInventoryViewModel)
    {
        InInventoryViewModel->OnEquipmentStateChanged.AddUObject(this, &ThisClass::Refresh);
    }

    /* 항상 첫 화면부터 보인다. 내용을 채운 뒤에 연다 (위젯은 열릴 때 내용을 읽는다) */
    Refresh();
    SetIsOpen(true);
}

void UROPViewModelLegionArmExchange::CloseScreen()
{
    OnExchangeRequested.Clear();
    OnCloseRequested.Clear();
    UnbindInventory();
    EndSelect();

    SetIsOpen(false);
    SetInputSuspended(false);
}
#pragma endregion

#pragma region [View]
void UROPViewModelLegionArmExchange::BeginSelect()
{
    if (!bIsOpen || GetInputSuspended() || bIsSelecting)
    {
        return;
    }

    /* 목록을 채운 뒤에 알린다. 지금 장착한 리전 암부터 고른 상태로 시작한다 */
    RefreshArms();
    SetIsSelecting(true);
}

void UROPViewModelLegionArmExchange::EndSelect()
{
    SetIsSelecting(false);
    SetSelectedArm(nullptr);
}

void UROPViewModelLegionArmExchange::SelectArm(UROPViewModelInventoryItem* Item)
{
    if (!bIsSelecting || GetInputSuspended() || !Item || !Arms.Contains(Item))
    {
        return;
    }

    Item->SetIsNew(false);
    SetSelectedArm(Item);
}

void UROPViewModelLegionArmExchange::RequestExchange()
{
    if (!bIsOpen || GetInputSuspended() || !CanExchange())
    {
        return;
    }

    /* 호스트에서는 요청 안에서 바로 Refresh가 불려 선택이 바뀔 수 있으므로 값을 먼저 복사한다 */
    const FGuid EntryId = SelectedArm->GetEntryId();
    OnExchangeRequested.Broadcast(EntryId);
}

void UROPViewModelLegionArmExchange::RequestClose()
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    /* 받는 쪽에서 화면을 닫으며 연결을 비우므로 복사본으로 알린다 */
    const FROPOnLegionArmExchangeCloseRequested Delegate = OnCloseRequested;
    Delegate.Broadcast();
}
#pragma endregion

void UROPViewModelLegionArmExchange::SetIsOpen(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, bNewValue);
}

void UROPViewModelLegionArmExchange::Refresh()
{
    const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get();
    const UROPInventoryManagerComponent* Inventory = InventoryVM ? InventoryVM->GetBoundInventory() : nullptr;
    const FROPInventoryEntry* Entry = Inventory ? Inventory->GetEquippedEntry(ROPGameplayTags::Item_EquipmentSlots_LegionArm_1) : nullptr;

    UROPViewModelInventoryItem* NewEquippedArm = Entry ? InventoryVM->FindItem(Entry->EntryId) : nullptr;
    UE_MVVM_SET_PROPERTY_VALUE(EquippedArm, NewEquippedArm);

    if (bIsSelecting)
    {
        RefreshArms();
    }
}

void UROPViewModelLegionArmExchange::RefreshArms()
{
    TArray<TObjectPtr<UROPViewModelInventoryItem>> NewArms;
    if (const UROPViewModelInventory* InventoryVM = InventoryViewModel.Get())
    {
        InventoryVM->GetAllItems(NewArms);
        NewArms.RemoveAll([](const TObjectPtr<UROPViewModelInventoryItem>& Item)
        {
            return !Item || !Item->CanEquipTo(ROPGameplayTags::Item_EquipmentSlots_LegionArm_1);
        });
        UROPViewModelInventorySection::SortItems(NewArms);
    }

    if (Arms != NewArms)
    {
        Arms = MoveTemp(NewArms);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Arms);
    }

    /* 고르던 것이 남아 있으면 유지, 없으면 장착 중인 리전 암 → 첫 번째 */
    if (!SelectedArm || !Arms.Contains(SelectedArm))
    {
        SetSelectedArm(Arms.Contains(EquippedArm) ? EquippedArm.Get() : (Arms.IsEmpty() ? nullptr : Arms[0].Get()));
    }
}

void UROPViewModelLegionArmExchange::SetIsSelecting(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsSelecting, bNewValue);
}

void UROPViewModelLegionArmExchange::SetSelectedArm(UROPViewModelInventoryItem* NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(SelectedArm, NewValue);
}

void UROPViewModelLegionArmExchange::UnbindInventory()
{
    if (UROPViewModelInventory* InventoryVM = InventoryViewModel.Get())
    {
        InventoryVM->OnEquipmentStateChanged.RemoveAll(this);
    }
    InventoryViewModel.Reset();
}
