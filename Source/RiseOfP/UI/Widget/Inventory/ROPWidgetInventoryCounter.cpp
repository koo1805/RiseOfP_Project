#include "ROPWidgetInventoryCounter.h"
#include <Components/TextBlock.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

void UROPWidgetInventoryCounter::SetItem(UROPViewModelInventoryItem* InItem)
{
    if (InItem != Item)
    {
        UnbindItem();

        Item = InItem;
        if (Item)
        {
            using FDescriptor = UROPViewModelInventoryItem::FFieldNotificationClassDescriptor;
            const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
                INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleItemFieldChanged);

            Item->AddFieldValueChangedDelegate(FDescriptor::Quantity, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::StorageQuantity, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::MaxStackCount, Delegate);
            Item->AddFieldValueChangedDelegate(FDescriptor::IsBasicItem, Delegate);
        }
    }

    Refresh();
}

void UROPWidgetInventoryCounter::NativeDestruct()
{
    UnbindItem();

    Super::NativeDestruct();
}

void UROPWidgetInventoryCounter::UnbindItem()
{
    if (Item)
    {
        Item->RemoveAllFieldValueChangedDelegates(this);
        Item = nullptr;
    }
}

void UROPWidgetInventoryCounter::HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    Refresh();
}

void UROPWidgetInventoryCounter::Refresh()
{
    if (Text_InBag_Value)
    {
        FFormatNamedArguments Args;
        Args.Add(TEXT("Count"), Item ? Item->GetQuantity() : 0);
        Args.Add(TEXT("Max"), Item ? Item->GetMaxStackCount() : 0);
        Text_InBag_Value->SetText(FText::Format(BagFormat, Args));
    }
    if (Text_InLocker_Value)
    {
        /* 기본 아이템은 창고에 보관하지 않는다 (AddItem과 같은 기준) */
        const bool bCanStore = !Item || !Item->IsBasicItem();
        Text_InLocker_Value->SetText(bCanStore
            ? FText::AsNumber(Item ? Item->GetStorageQuantity() : 0)
            : LockerUnavailableText);
    }
}