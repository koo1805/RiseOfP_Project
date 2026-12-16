// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetTabEntry.h"
#include <Components/TextBlock.h>
#include <Components/Image.h>

void UROPWidgetTabEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    if (const UROPUITabItem* Item = Cast<UROPUITabItem>(ListItemObject))
    {
        if (Label)
        {
            Label->SetText(Item->Label);
        }

        /* 아이콘이 빈 탭은 BP에 배치된 그림을 그대로 둔다 */
        if (Icon && !Item->Icon.IsNull())
        {
            Icon->SetBrushFromSoftTexture(Item->Icon, false);
        }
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

        /* BP 기본 표시 상태에 기대지 않는다 (아이콘 탭 BP는 Label이 Collapsed로 놓여 있다) */
        const bool bShowLabel = !bShowLabelOnlyWhenSelected || bIsSelected;
        Label->SetVisibility(bShowLabel ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    for (const FName& PartName : SelectedWidgetNames)
    {
        if (UWidget* Part = FindPart(PartName))
        {
            Part->SetVisibility(bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }

    OnSelectionVisualChanged(bIsSelected);
}

void UROPWidgetTabEntry::SetHoverVisible(bool bVisible)
{
    for (const FName& PartName : HoverWidgetNames)
    {
        if (UWidget* Part = FindPart(PartName))
        {
            Part->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}

UWidget* UROPWidgetTabEntry::FindPart(FName PartName) const
{
    if (PartName.IsNone())
    {
        return nullptr;
    }

    if (UWidget* Part = GetWidgetFromName(PartName))
    {
        return Part;
    }

    return SelectedBG ? SelectedBG->GetWidgetFromName(PartName) : nullptr;
}