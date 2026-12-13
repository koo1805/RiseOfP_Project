// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetTravelChapterTab.h"
#include <Components/Image.h>
#include <Engine/Texture2D.h>
#include <UI/ViewModel/ROPViewModelTravel.h>

void UROPWidgetTravelChapterTab::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    const UROPUITravelChapterItem* ChapterItem = Cast<UROPUITravelChapterItem>(ListItemObject);
    if (Img_TabNum && ChapterItem)
    {
        /* 그림이 없는 챕터는 위젯 BP에 넣어 둔 그림을 그대로 쓴다 */
        if (UTexture2D* TabIcon = ChapterItem->Chapter.TabIcon.LoadSynchronous())
        {
            Img_TabNum->SetBrushFromTexture(TabIcon, false);
        }
    }

    /* 항목 위젯은 재사용되므로 지금 상태로 다시 맞춘다 */
    SetHoverVisible(false);
    RefreshSelectionVisual(IsListItemSelected());
}

void UROPWidgetTravelChapterTab::NativeOnItemSelectionChanged(bool bIsSelected)
{
    IUserObjectListEntry::NativeOnItemSelectionChanged(bIsSelected);

    RefreshSelectionVisual(bIsSelected);
}

void UROPWidgetTravelChapterTab::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetHoverVisible(true);
}

void UROPWidgetTravelChapterTab::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetHoverVisible(false);
}

void UROPWidgetTravelChapterTab::RefreshSelectionVisual(bool bIsSelected)
{
    const ESlateVisibility SelectVisibility = bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
    if (Img_Select_1)
    {
        Img_Select_1->SetVisibility(SelectVisibility);
    }

    if (Img_Select_2)
    {
        Img_Select_2->SetVisibility(SelectVisibility);
    }

    if (Img_TabNum)
    {
        Img_TabNum->SetColorAndOpacity(bIsSelected ? SelectedIconColor : NormalIconColor);
    }

    OnSelectionVisualChanged(bIsSelected);
}

void UROPWidgetTravelChapterTab::SetHoverVisible(bool bVisible)
{
    if (Img_Hover)
    {
        Img_Hover->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
