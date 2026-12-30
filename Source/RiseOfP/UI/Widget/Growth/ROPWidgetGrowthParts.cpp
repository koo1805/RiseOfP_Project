// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGrowthParts.h"
#include <Components/Button.h>
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Engine/Texture2D.h>

#pragma region [UROPWidgetGrowthSelectable]
void UROPWidgetGrowthSelectable::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (Btn)
    {
        Btn->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleClicked);
    }

    SetSelected(false);
    SetFxVisible(HoverGroupName, false);
}

void UROPWidgetGrowthSelectable::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetFxVisible(HoverGroupName, true);
}

void UROPWidgetGrowthSelectable::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetFxVisible(HoverGroupName, false);
}

void UROPWidgetGrowthSelectable::SetSelected(bool bSelected)
{
    SetFxVisible(SelectImageName, bSelected);
}

void UROPWidgetGrowthSelectable::HandleClicked()
{
    OnPartClicked.Broadcast(Index);
}

void UROPWidgetGrowthSelectable::SetFxVisible(const FName& WidgetName, bool bVisible)
{
    if (UWidget* Widget = FX_Select ? FX_Select->GetWidgetFromName(WidgetName) : nullptr)
    {
        Widget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}
#pragma endregion

#pragma region [UROPWidgetGrowthStat]
void UROPWidgetGrowthStat::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    if (Btn_Down)
    {
        Btn_Down->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleDownClicked);
    }
    if (Btn_Up)
    {
        Btn_Up->OnClicked.AddUniqueDynamic(this, &ThisClass::HandleUpClicked);
    }
}

void UROPWidgetGrowthStat::SetData(const FROPGrowthStatView& InData)
{
    if (Img_Icon && !InData.Icon.IsNull())
    {
        Img_Icon->SetBrushFromSoftTexture(InData.Icon);
    }
    if (Text_Label)
    {
        Text_Label->SetText(InData.Label);
    }
    if (Text_Value)
    {
        Text_Value->SetText(FText::AsNumber(InData.PlannedValue));
        Text_Value->SetColorAndOpacity(FSlateColor(InData.PlannedValue > InData.CurrentValue ? RaisedColor : NormalColor));
    }
    if (Btn_Down)
    {
        Btn_Down->SetIsEnabled(InData.bCanDecrease);
    }
    if (Btn_Up)
    {
        Btn_Up->SetIsEnabled(InData.bCanIncrease);
    }
}

void UROPWidgetGrowthStat::HandleDownClicked()
{
    OnStepRequested.Broadcast(Index, -1);
}

void UROPWidgetGrowthStat::HandleUpClicked()
{
    OnStepRequested.Broadcast(Index, 1);
}
#pragma endregion

#pragma region [UROPWidgetGrowthButton]
void UROPWidgetGrowthButton::SetLabel(const FText& InLabel)
{
    if (Text_Upgrade)
    {
        Text_Upgrade->SetText(InLabel);
    }
}
#pragma endregion

#pragma region [UROPWidgetGrowthPreviewRow]
void UROPWidgetGrowthPreviewRow::SetData(const FROPGrowthPreviewRow& InData)
{
    const int32 CurrentValue = FMath::RoundToInt32(InData.CurrentValue);
    const int32 ExpectedValue = FMath::RoundToInt32(InData.ExpectedValue);
    const ESlateVisibility ChangeVisibility = CurrentValue != ExpectedValue ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;

    if (Text_Label)
    {
        Text_Label->SetText(InData.Label);
    }
    if (Text_Current)
    {
        Text_Current->SetText(FText::AsNumber(CurrentValue));
    }
    if (Img_Arrow)
    {
        Img_Arrow->SetVisibility(ChangeVisibility);
    }
    if (Text_Expected)
    {
        Text_Expected->SetText(FText::AsNumber(ExpectedValue));
        Text_Expected->SetVisibility(ChangeVisibility);
    }
}
#pragma endregion                                     