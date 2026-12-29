// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetLegionArmFeature.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Engine/Texture2D.h>

void UROPWidgetLegionArmFeature::SetFeature(const FText& InName, const FText& InDescription, UTexture2D* InIcon)
{
    if (Text_Title)
    {
        Text_Title->SetText(InName);
    }

    if (Text_Info)
    {
        Text_Info->SetText(InDescription);
    }

    if (UImage* IconImage = Icon_Reinforce ? Cast<UImage>(Icon_Reinforce->GetWidgetFromName(IconImageName)) : nullptr)
    {
        IconImage->SetBrushFromTexture(InIcon, false);
        IconImage->SetVisibility(InIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
}
