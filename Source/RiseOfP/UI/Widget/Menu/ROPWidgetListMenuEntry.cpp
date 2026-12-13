// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetListMenuEntry.h"
#include <Components/TextBlock.h>
#include <Components/ListView.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>

void UROPWidgetListMenuEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    const UROPUIMenuItem* Item = Cast<UROPUIMenuItem>(ListItemObject);
    if (Label && Item)
    {
        Label->SetText(Item->Entry.Label);
    }

    /* 항목 위젯은 재사용되므로 지금 상태로 다시 맞춘다 */
    SetHoverVisible(IsHovered());
    RefreshSelectionVisual(IsListItemSelected());
}

void UROPWidgetListMenuEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
    IUserObjectListEntry::NativeOnItemSelectionChanged(bIsSelected);

    RefreshSelectionVisual(bIsSelected);
}

void UROPWidgetListMenuEntry::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetHoverVisible(true);
}

void UROPWidgetListMenuEntry::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetHoverVisible(false);
}

void UROPWidgetListMenuEntry::SetHoverVisible(bool bVisible)
{
    if (Selected && !HoverGroupName.IsNone())
    {
        if (UWidget* HoverGroup = Selected->GetWidgetFromName(HoverGroupName))
        {
            HoverGroup->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}

void UROPWidgetListMenuEntry::RefreshSelectionVisual(bool bIsSelected)
{
    if (Selected && !SelectImageName.IsNone())
    {
        if (UWidget* SelectImage = Selected->GetWidgetFromName(SelectImageName))
        {
            SelectImage->SetVisibility(bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }

    OnSelectionVisualChanged(bIsSelected);
}
