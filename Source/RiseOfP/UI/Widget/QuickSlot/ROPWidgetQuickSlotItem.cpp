#include "ROPWidgetQuickSlotItem.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Engine/Texture2D.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>

void UROPWidgetQuickSlotItem::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (const FName& PartName : UnusedWidgetNames)
    {
        if (UWidget* Part = GetWidgetFromName(PartName))
        {
            Part->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    for (const FName& PartName : AlwaysShownWidgetNames)
    {
        if (UWidget* Part = GetWidgetFromName(PartName))
        {
            Part->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
    }

    SetSelected(false);
    RefreshAll();
}

void UROPWidgetQuickSlotItem::NativeDestruct()
{
    UnbindItem();

    Super::NativeDestruct();
}

void UROPWidgetQuickSlotItem::SetItem(UROPViewModelInventoryItem* InItem)
{
    if (Item == InItem)
    {
        return;
    }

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
        Item->AddFieldValueChangedDelegate(FDescriptor::IsDepleted, Delegate);
    }

    RefreshAll();
}

void UROPWidgetQuickSlotItem::SetSelected(bool bSelected)
{
    for (const FName& PartName : SelectedWidgetNames)
    {
        if (UWidget* Part = GetWidgetFromName(PartName))
        {
            Part->SetVisibility(bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}

void UROPWidgetQuickSlotItem::SetQuantityShown(bool bShown)
{
    bQuantityShown = bShown;
    RefreshQuantity();
}

void UROPWidgetQuickSlotItem::UnbindItem()
{
    if (Item)
    {
        Item->RemoveAllFieldValueChangedDelegates(this);
        Item = nullptr;
    }
}

void UROPWidgetQuickSlotItem::HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelInventoryItem::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::Icon)                                                        { RefreshIcon(); }
    else if (FieldId == FDescriptor::Quantity || FieldId == FDescriptor::ShouldShowQuantity) { RefreshQuantity(); }
    else if (FieldId == FDescriptor::IsDepleted)                                             { RefreshDepleted(); }
}

void UROPWidgetQuickSlotItem::RefreshAll()
{
    RefreshIcon();
    RefreshQuantity();
    RefreshDepleted();
}

void UROPWidgetQuickSlotItem::RefreshIcon()
{
    if (!Img_Icon)
    {
        return;
    }

    const TSoftObjectPtr<UTexture2D> Icon = Item ? Item->GetIcon() : TSoftObjectPtr<UTexture2D>();
    if (Icon.IsNull())
    {
        Img_Icon->SetVisibility(ESlateVisibility::Hidden);
        return;
    }

    Img_Icon->SetBrushFromSoftTexture(Icon);
    Img_Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UROPWidgetQuickSlotItem::RefreshQuantity()
{
    if (!Text_Count)
    {
        return;
    }

    const bool bShow = bQuantityShown && Item && Item->ShouldShowQuantity();
    if (bShow)
    {
        Text_Count->SetText(FText::AsNumber(Item->GetQuantity()));
        Text_Count->ForceLayoutPrepass();   // RetainerBox 안에서 새 문자열이 배치되지 않는 경우 대비
    }
    Text_Count->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UROPWidgetQuickSlotItem::RefreshDepleted()
{
    const float Opacity = (Item && Item->IsDepleted()) ? DepletedOpacity : 1.f;

    if (Img_Icon)
    {
        Img_Icon->SetRenderOpacity(Opacity);
    }
    if (Text_Count)
    {
        Text_Count->SetRenderOpacity(Opacity);
    }
}