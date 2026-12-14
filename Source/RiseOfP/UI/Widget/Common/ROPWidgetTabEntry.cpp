// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetTabEntry.h"
#include <Components/TextBlock.h>

void UROPWidgetTabEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    const UROPUITabItem* Item = Cast<UROPUITabItem>(ListItemObject);
    if (Label && Item)
    {
        Label->SetText(Item->Label);
    }

    RefreshSelectionVisual(IsListItemSelected());
    SetHoverVisible(false);
}

void UROPWidgetTabEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
    IUserObjectListEntry::NativeOnItemSelectionChanged(bIsSelected);

    RefreshSelectionVisual(bIsSelected);
}

void UROPWidgetTabEntry::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetHoverVisible(true);
}

void UROPWidgetTabEntry::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetHoverVisible(false);
}

void UROPWidgetTabEntry::RefreshSelectionVisual(bool bIsSelected)
{
    if (Label)
    {
        Label->SetColorAndOpacity(FSlateColor(bIsSelected ? SelectedLabelColor : NormalLabelColor));
    }

    if (UWidget* SelectedGroup = (SelectedBG && !SelectedGroupName.IsNone()) ? SelectedBG->GetWidgetFromName(SelectedGroupName) : nullptr)
    {
        SelectedGroup->SetVisibility(bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }

    OnSelectionVisualChanged(bIsSelected);
}

void UROPWidgetTabEntry::SetHoverVisible(bool bVisible)
{
    if (!SelectedBG)
    {
        return;
    }

    for (const FName& HoverName : HoverWidgetNames)
    {
        if (UWidget* HoverWidget = SelectedBG->GetWidgetFromName(HoverName))
        {
            HoverWidget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}
