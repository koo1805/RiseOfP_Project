// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPWidgetIndicator.h"
#include <Components/Image.h>
#include <Materials/MaterialInstanceDynamic.h>

namespace
{
    /* UIM_SaveIndicator_Gauge가 Time 노드 대신 읽는 시간 파라미터 */
    const FName IndicatorTimeParameterName(TEXT("IndicatorTime (not original)"));
}

void UROPWidgetIndicator::NativeConstruct()
{
    Super::NativeConstruct();

    GaugeMaterial = Img_Gauge ? Img_Gauge->GetDynamicMaterial() : nullptr;

    ElapsedTime = 0.f;
    UpdateIndicator();
}

void UROPWidgetIndicator::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    ElapsedTime += InDeltaTime;
    UpdateIndicator();
}

void UROPWidgetIndicator::UpdateIndicator()
{
    auto SetAngle = [this](UImage* Gear, float DegreesPerSecond)
    {
        if (Gear)
        {
            Gear->SetRenderTransformAngle(FMath::Fmod(ElapsedTime * DegreesPerSecond, 360.f));
        }
    };

    SetAngle(Img_Gear0, Gear0DegreesPerSecond);
    SetAngle(Img_Gear1, Gear1DegreesPerSecond);
    SetAngle(Img_Gear2, Gear2DegreesPerSecond);

    if (GaugeMaterial)
    {
        GaugeMaterial->SetScalarParameterValue(IndicatorTimeParameterName, ElapsedTime);
    }
}
