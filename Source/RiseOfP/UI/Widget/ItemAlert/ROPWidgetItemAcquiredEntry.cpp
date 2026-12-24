// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPWidgetItemAcquiredEntry.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <UI/ViewModel/ROPViewModelItemAcquired.h>

void UROPWidgetItemAcquiredEntry::SetItem(const FROPAcquiredItemInfo& Info)
{
    if (Text_ItemLabel_1)
    {
        Text_ItemLabel_1->SetText(Info.ItemName);
    }

    if (Text_Count)
    {
        Text_Count->SetText(FText::AsNumber(Info.Quantity));
        Text_Count->SetVisibility(Info.Quantity > 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    auto RefreshIcon = [&Info](UImage* Image, bool bUse)
    {
        if (!Image)
        {
            return;
        }

        const bool bShow = bUse && !Info.Icon.IsNull();
        if (bShow)
        {
            Image->SetBrushFromSoftTexture(Info.Icon);
        }
        Image->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    };
    RefreshIcon(Img_Item, !Info.bIsWeapon);
    RefreshIcon(Img_Heroic, Info.bIsWeapon);

    Elapsed = 0.f;
    bFinished = false;
    UpdateTransition();
}

void UROPWidgetItemAcquiredEntry::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (bFinished)
    {
        return;
    }

    Elapsed += InDeltaTime;
    UpdateTransition();

    if (Elapsed >= ShowTime + HoldTime + HideTime)
    {
        bFinished = true;
        OnFinished.ExecuteIfBound(this);
    }
}

void UROPWidgetItemAcquiredEntry::UpdateTransition()
{
    const float ShowAlpha = FMath::Clamp(Elapsed / FMath::Max(ShowTime, 0.01f), 0.f, 1.f);
    const float HideAlpha = FMath::Clamp((Elapsed - ShowTime - HoldTime) / FMath::Max(HideTime, 0.01f), 0.f, 1.f);
    const float Eased = FMath::InterpEaseOut(0.f, 1.f, ShowAlpha, 3.f);

    SetRenderTranslation(ShowOffset * (1.f - Eased));
    SetRenderOpacity(Eased * (1.f - HideAlpha));
}