// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetSettingRow.h"
#include <Animation/WidgetAnimation.h>
#include <Components/Button.h>
#include <Components/TextBlock.h>

void UROPWidgetSettingRow::NativePreConstruct()
{
    Super::NativePreConstruct();

    /* 디자이너에서도 문구가 보이게 한다 */
    if (Label && !LabelText.IsEmpty())
    {
        Label->SetText(LabelText);
    }
}

void UROPWidgetSettingRow::NativeConstruct()
{
    Super::NativeConstruct();

    if (Btn)
    {
        Btn->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleButtonClicked);
        Btn->OnHovered.AddUniqueDynamic(this, &ThisClass::HandleButtonHovered);
    }

    RefreshVisual();
}

void UROPWidgetSettingRow::NativeDestruct()
{
    if (Btn)
    {
        Btn->OnClicked.RemoveDynamic(this, &ThisClass::HandleButtonClicked);
        Btn->OnHovered.RemoveDynamic(this, &ThisClass::HandleButtonHovered);
    }

    Super::NativeDestruct();
}

void UROPWidgetSettingRow::SetRowSelected(bool bSelected)
{
    if (bRowSelected == bSelected)
    {
        return;
    }

    bRowSelected = bSelected;
    RefreshVisual();
}

void UROPWidgetSettingRow::RefreshVisual()
{
    if (Label)
    {
        Label->SetColorAndOpacity(FSlateColor(bRowSelected ? SelectedColor : NormalColor));
    }

    if (Group_Hovered)
    {
        Group_Hovered->SetVisibility(bRowSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    if (Ani_Hover)
    {
        if (bRowSelected)
        {
            PlayAnimation(Ani_Hover);
        }
        else
        {
            StopAnimation(Ani_Hover);
        }
    }
}

void UROPWidgetSettingRow::HandleButtonClicked()
{
    OnClicked.Broadcast(this);
}

void UROPWidgetSettingRow::HandleButtonHovered()
{
    OnHovered.Broadcast(this);
}
