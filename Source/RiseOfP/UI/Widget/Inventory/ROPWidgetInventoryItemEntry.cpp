#include "ROPWidgetInventoryItemEntry.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Engine/Texture2D.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

namespace ROPItemEntry
{
    static void SetShown(UWidget* Widget, bool bShown)
    {
        if (Widget)
        {
            Widget->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}

void UROPWidgetInventoryItemEntry::InitAsSlot()
{
    bIsSlot = true;
    SetIsFocusable(false);
    RefreshEquipped();
}

void UROPWidgetInventoryItemEntry::SetSlotItem(UROPViewModelInventoryItem* InItem)
{
    BindItem(InItem);
}

void UROPWidgetInventoryItemEntry::SetSlotSelected(bool bInSelected)
{
    SetPartShown(SelectWidgetName, bInSelected);
}

void UROPWidgetInventoryItemEntry::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    IconImage = Cast<UImage>(GetWidgetFromName(IconImageName));
    
    for (const FName& PartName : UnusedWidgetNames)
    {
        if (UWidget* Part = GetWidgetFromName(PartName))
        {
            Part->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

}

void UROPWidgetInventoryItemEntry::NativeDestruct()
{
    UnbindItem();

    Super::NativeDestruct();
}

void UROPWidgetInventoryItemEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    BindItem(Cast<UROPViewModelInventoryItem>(ListItemObject));

    /* 재사용된 칸 : 선택·호버도 지금 상태로 */
    SetPartShown(HoverWidgetName, Item && IsHovered());
    SetPartShown(SelectWidgetName, Item && IsListItemSelected());
}

void UROPWidgetInventoryItemEntry::NativeOnEntryReleased()
{
    IUserObjectListEntry::NativeOnEntryReleased();

    UnbindItem();
}

void UROPWidgetInventoryItemEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
    IUserObjectListEntry::NativeOnItemSelectionChanged(bIsSelected);

    SetPartShown(SelectWidgetName, Item && bIsSelected);
}

void UROPWidgetInventoryItemEntry::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetPartShown(HoverWidgetName, bIsSlot || Item != nullptr);
}

void UROPWidgetInventoryItemEntry::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetPartShown(HoverWidgetName, false);
}

FReply UROPWidgetInventoryItemEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry,
    const FPointerEvent& InMouseEvent)
{
    /* 목록 항목일 때는 처리하지 않는다 (TileView가 클릭을 받아야 한다) */
    if (bIsSlot && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        OnSlotClicked.Broadcast();
        return FReply::Handled();
    }

    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UROPWidgetInventoryItemEntry::BindItem(UROPViewModelInventoryItem* InItem)
{
    UnbindItem();

    Item = InItem;
    if (Item)
    {
        using FDescriptor = UROPViewModelInventoryItem::FFieldNotificationClassDescriptor;
        const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleItemFieldChanged);

        Item->AddFieldValueChangedDelegate(FDescriptor::Icon, Delegate);
        Item->AddFieldValueChangedDelegate(FDescriptor::Quantity, Delegate);
        Item->AddFieldValueChangedDelegate(FDescriptor::ShouldShowQuantity, Delegate);
        //Item->AddFieldValueChangedDelegate(FDescriptor::IsBagFull, Delegate);
        Item->AddFieldValueChangedDelegate(FDescriptor::IsDepleted, Delegate);
        Item->AddFieldValueChangedDelegate(FDescriptor::IsEquipped, Delegate);
        Item->AddFieldValueChangedDelegate(FDescriptor::bIsNew, Delegate);
    }

    RefreshAll();
}

void UROPWidgetInventoryItemEntry::UnbindItem()
{
    if (Item)
    {
        Item->RemoveAllFieldValueChangedDelegates(this);
        Item = nullptr;
    }
}

void UROPWidgetInventoryItemEntry::HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelInventoryItem::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::Icon)                                                       { RefreshIcon(); }
    else if (FieldId == FDescriptor::Quantity || FieldId == FDescriptor::ShouldShowQuantity) { RefreshQuantity(); }
    //else if (FieldId == FDescriptor::IsBagFull)                                             { RefreshBagFull(); }
    else if (FieldId == FDescriptor::IsDepleted)                                            { RefreshDepleted(); }
    else if (FieldId == FDescriptor::IsEquipped)                                            { RefreshEquipped(); }
    else if (FieldId == FDescriptor::bIsNew)                                                { RefreshNew(); }
}

void UROPWidgetInventoryItemEntry::RefreshAll()
{
    RefreshIcon();
    RefreshQuantity();
    //RefreshBagFull();
    RefreshDepleted();
    RefreshEquipped();
    RefreshNew();
}

void UROPWidgetInventoryItemEntry::RefreshIcon()
{
    if (!IconImage)
    {
        return;
    }

    const TSoftObjectPtr<UTexture2D> Icon = Item ? Item->GetIcon() : TSoftObjectPtr<UTexture2D>();
    if (Icon.IsNull())
    {
        IconImage->SetVisibility(ESlateVisibility::Hidden);
        return;
    }

    IconImage->SetBrushFromSoftTexture(Icon);
    IconImage->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UROPWidgetInventoryItemEntry::RefreshQuantity()
{
    if (!Text_Count)
    {
        return;
    }

    const bool bShow = Item && Item->ShouldShowQuantity();
    if (bShow)
    {
        Text_Count->SetText(FText::AsNumber(Item->GetQuantity()));
    }
    ROPItemEntry::SetShown(Text_Count, bShow);
}

// void UROPWidgetInventoryItemEntry::RefreshBagFull()
// {
//     ROPItemEntry::SetShown(Img_Max, Item && Item->IsBagFull());
// }

void UROPWidgetInventoryItemEntry::RefreshDepleted()
{
    const float Opacity = (Item && Item->IsDepleted()) ? DepletedOpacity : 1.f;

    if (IconImage)
    {
        IconImage->SetRenderOpacity(Opacity);
    }
    if (Text_Count)
    {
        Text_Count->SetRenderOpacity(Opacity);
    }
}

void UROPWidgetInventoryItemEntry::RefreshEquipped()
{
    ROPItemEntry::SetShown(Img_Equip, !bIsSlot && Item && Item->IsEquipped());
}

void UROPWidgetInventoryItemEntry::RefreshNew()
{
    ROPItemEntry::SetShown(Img_New_Dot, Item && Item->GetIsNew());
}

void UROPWidgetInventoryItemEntry::SetPartShown(FName PartName, bool bShown) const
{
    if (PartName.IsNone())
    {
        return;
    }

    UWidget* Part = GetWidgetFromName(PartName);
    if (!Part && Selected)
    {
        Part = Selected->GetWidgetFromName(PartName);
    }

    /* 선택·호버 테두리는 자리를 유지해야 하므로 Hidden */
    if (Part)
    {
        Part->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
}