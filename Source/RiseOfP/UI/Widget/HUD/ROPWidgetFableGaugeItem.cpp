// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetFableGaugeItem.h"
#include <Components/Image.h>
#include <Components/CanvasPanelSlot.h>
#include <Animation/WidgetAnimation.h>

void UROPWidgetFableGaugeItem::NativeConstruct()
{
    Super::NativeConstruct();

    if (const UCanvasPanelSlot* FillSlot = Fill ? Cast<UCanvasPanelSlot>(Fill->Slot) : nullptr)
    {
        if (FullFillWidth <= 0.f)
        {
            FullFillWidth = FillSlot->GetSize().X;
        }
    }

    if (Fill && !bPartialFillColorCached)
    {
        PartialFillColor = Fill->GetColorAndOpacity();
        bPartialFillColorCached = true;
    }

    /* 다시 만들어진 경우 마지막 비율로 맞춘다 */
    if (CurrentRatio >= 0.f)
    {
        const float Ratio = CurrentRatio;
        CurrentRatio = -1.f;
        SetFillRatio(Ratio);
    }
}

void UROPWidgetFableGaugeItem::SetFillRatio(float Ratio)
{
    Ratio = FMath::Clamp(Ratio, 0.f, 1.f);
    if (FMath::IsNearlyEqual(Ratio, CurrentRatio))
    {
        return;
    }

    const bool bWasFull = CurrentRatio >= 1.f;
    const bool bFirstValue = CurrentRatio < 0.f;
    const bool bFull = Ratio >= 1.f;
    CurrentRatio = Ratio;

    if (Fill)
    {
        Fill->SetVisibility(Ratio > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

        /* 가득 찬 칸은 밝은 색, 덜 찬 칸은 배치된 색 */
        if (bPartialFillColorCached)
        {
            Fill->SetColorAndOpacity(bFull ? FullFillColor : PartialFillColor);
        }

        if (UCanvasPanelSlot* FillSlot = Cast<UCanvasPanelSlot>(Fill->Slot))
        {
            if (FullFillWidth > 0.f)
            {
                FillSlot->SetSize(FVector2D(FullFillWidth * Ratio, FillSlot->GetSize().Y));
            }
        }
    }

    if (Light_Active)
    {
        Light_Active->SetVisibility(bFull ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    /* 막 가득 찬 순간만 (처음 값으로 이미 가득 차 있으면 재생하지 않는다) */
    if (bFull && !bWasFull && !bFirstValue && Ani_Effect)
    {
        PlayAnimation(Ani_Effect);
    }
}
