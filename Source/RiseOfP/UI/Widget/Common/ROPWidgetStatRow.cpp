// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetStatRow.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Engine/Texture2D.h>

namespace ROPStatRow
{
    static void SetShown(UWidget* Widget, bool bShown)
    {
        if (Widget)
        {
            Widget->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        }
    }
}

#pragma region [UROPWidgetStatRow]
void UROPWidgetStatRow::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    ROPStatRow::SetShown(Element, false);
    ROPStatRow::SetShown(Diff, false);

    FableUnits.Reset();
    for (int32 Index = 0; ; ++Index)
    {
        UWidget* Unit = GetWidgetFromName(*FString::Printf(TEXT("%s%d"), *FableUnitPrefix, Index));
        if (!Unit)
        {
            break;
        }
        FableUnits.Add(Unit);
    }
}

void UROPWidgetStatRow::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    const UROPUIStatRowItem* RowItem = Cast<UROPUIStatRowItem>(ListItemObject);
    SetData(RowItem ? RowItem->Data : FROPStatRowData());
}

void UROPWidgetStatRow::SetData(const FROPStatRowData& InData)
{
    if (Text_Label)
    {
        Text_Label->SetText(InData.Label);
    }

    if (Img_Icon)
    {
        const bool bHasIcon = !InData.Icon.IsNull();
        if (bHasIcon)
        {
            Img_Icon->SetBrushFromSoftTexture(InData.Icon);
        }
        ROPStatRow::SetShown(Img_Icon, bHasIcon);
    }

    /* 값은 오른쪽 칸(3)부터 채운다. 1개면 3, 2개면 2·3, 3개면 1·2·3 */
    UWidget* const Boxes[] = { Stat_1, Stat_2, Stat_3 };
    UTextBlock* const Texts[] = { Text_Value_1, Text_Value_2, Text_Value_3 };
    const int32 Count = FMath::Min(InData.Values.Num(), 3);
    const int32 First = 3 - Count;

    for (int32 Index = 0; Index < 3; ++Index)
    {
        const bool bUsed = Index >= First;
        ROPStatRow::SetShown(Boxes[Index], bUsed);
        if (Texts[Index])
        {
            Texts[Index]->SetText(bUsed ? InData.Values[Index - First] : FText::GetEmpty());
        }
    }

    ROPStatRow::SetShown(Stat_Slash_01, First <= 0);
    ROPStatRow::SetShown(Stat_Slash_02, First <= 1);

    ROPStatRow::SetShown(Stat_Fable, InData.FableCost > 0);
    for (int32 Index = 0; Index < FableUnits.Num(); ++Index)
    {
        ROPStatRow::SetShown(FableUnits[Index], Index < InData.FableCost);
    }
}
#pragma endregion

#pragma region [UROPWidgetStatSimple]
void UROPWidgetStatSimple::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    ROPStatRow::SetShown(Img_Icon, false);
    ROPStatRow::SetShown(Diff, false);
}

void UROPWidgetStatSimple::SetData(const FROPStatSimpleData& InData)
{
    if (Text_Label)
    {
        Text_Label->SetText(InData.Label);
    }
    if (Text_Value)
    {
        Text_Value->SetText(InData.Value);
    }

    const bool bShowMotion = InData.HasMotionIcon();
    if (Img_Motion && bShowMotion)
    {
        Img_Motion->SetBrushFromSoftTexture(InData.MotionIcon);
    }

    ROPStatRow::SetShown(Text_Value, !bShowMotion);
    ROPStatRow::SetShown(Img_Motion, bShowMotion);
}
#pragma endregion