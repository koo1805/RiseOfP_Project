// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetTravelEntry.h"
#include <Components/TextBlock.h>
#include <Components/ListView.h>
#include <UI/ViewModel/ROPViewModelTravel.h>

void UROPWidgetTravelEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    const UROPUITravelItem* Item = Cast<UROPUITravelItem>(ListItemObject);
    if (Label && Item)
    {
        Label->SetText(Item->Destination.DisplayName);
    }

    /* 항목 위젯은 재사용되므로 지금 상태로 다시 맞춘다 */
    SetHoverVisible(IsHovered());
    RefreshSelectionVisual(IsListItemSelected());
}

void UROPWidgetTravelEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
    IUserObjectListEntry::NativeOnItemSelectionChanged(bIsSelected);

    RefreshSelectionVisual(bIsSelected);
}

void UROPWidgetTravelEntry::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetHoverVisible(true);
}

void UROPWidgetTravelEntry::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetHoverVisible(false);
}

void UROPWidgetTravelEntry::SetHoverVisible(bool bVisible)
{
    if (!Select_Bg_Left)
    {
        return;
    }

    for (const FName& HoverWidgetName : HoverWidgetNames)
    {
        if (UWidget* HoverWidget = Select_Bg_Left->GetWidgetFromName(HoverWidgetName))
        {
            HoverWidget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}

void UROPWidgetTravelEntry::RefreshSelectionVisual(bool bIsSelected)
{
    if (Select_Bg_Left && !SelectGroupName.IsNone())
    {
        if (UWidget* SelectGroup = Select_Bg_Left->GetWidgetFromName(SelectGroupName))
        {
            SelectGroup->SetVisibility(bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }

    /* 선택한 지역 앞의 붉은 표시 (선택하지 않은 줄은 자리만 남겨 글자 위치를 맞춘다) */
    if (Img_MyLocation)
    {
        Img_MyLocation->SetVisibility(bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }

    if (Label)
    {
        Label->SetColorAndOpacity(FSlateColor(bIsSelected ? SelectedLabelColor : NormalLabelColor));
    }

    OnSelectionVisualChanged(bIsSelected);
}
