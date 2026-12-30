// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetContextMenuEntry.h"
#include <Components/TextBlock.h>

void UROPWidgetContextMenuEntry::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    /* 빈 부분에서도 마우스를 받는다 */
    SetVisibility(ESlateVisibility::Visible);
    SetEntrySelected(false);
}

void UROPWidgetContextMenuEntry::SetLabel(const FText& InLabel)
{
    if (Label)
    {
        Label->SetText(InLabel);
    }
}

void UROPWidgetContextMenuEntry::SetEntrySelected(bool bInSelected)
{
    if (Img_Selected)
    {
        Img_Selected->SetVisibility(bInSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
}

FReply UROPWidgetContextMenuEntry::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    /* 멈춰 있는 커서 밑에 메뉴가 생겼을 때는 선택을 바꾸지 않는다 (실제로 움직였을 때만) */
    if (!InMouseEvent.GetCursorDelta().IsNearlyZero())
    {
        OnEntryHovered.Broadcast();
    }

    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UROPWidgetContextMenuEntry::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        OnEntryClicked.Broadcast();
        return FReply::Handled();
    }

    return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}