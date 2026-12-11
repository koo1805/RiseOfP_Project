// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetLoading.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Components/RichTextBlock.h>
#include <Components/CanvasPanelSlot.h>
#include <Engine/Texture2D.h>

void UROPWidgetLoading::InitLoadingScreen(UTexture2D* LoadingImage, const FText& LoadingTip)
{
    if (Img_Loading && LoadingImage)
    {
        /* 크기는 위젯 슬롯(1272×636)이 정하므로 브러시 크기는 맞추지 않는다 */
        Img_Loading->SetBrushFromTexture(LoadingImage, false);
    }

    if (Text)
    {
        Text->SetText(LoadingTip);
    }

    if (Btn_Next)
    {
        Btn_Next->SetVisibility(ESlateVisibility::Collapsed);
    }

    LastPercent = -1;
    SetLoadingProgress(0.f, EROPLoadingStage::None);

    OnLoadingScreenInitialized(LoadingImage);
}

void UROPWidgetLoading::SetLoadingProgress(float Progress, EROPLoadingStage Stage)
{
    LoadingProgress = FMath::Clamp(Progress, 0.f, 1.f);

    const int32 Percent = FMath::FloorToInt(LoadingProgress * 100.f);
    if (Percent != LastPercent)
    {
        LastPercent = Percent;
        if (Text_Progress)
        {
            Text_Progress->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), Percent)));
        }
    }

    UpdateNoseLength();

    OnLoadingProgressChanged(LoadingProgress, Stage);
}

void UROPWidgetLoading::UpdateNoseLength()
{
    UCanvasPanelSlot* NoseSlot = Img_ChNose ? Cast<UCanvasPanelSlot>(Img_ChNose->Slot) : nullptr;
    if (!NoseSlot)
    {
        return;
    }

    if (NoseFullSize.X < 0.f)
    {
        NoseFullSize = NoseSlot->GetSize();
    }

    /* 왼쪽(머리 쪽)은 고정, 오른쪽 코끝이 늘어난다 (슬롯 정렬 X = 0) */
    const float Length = FMath::Lerp(FMath::Min(NoseMinLength, NoseFullSize.X), NoseFullSize.X, LoadingProgress);
    NoseSlot->SetSize(FVector2D(Length, NoseFullSize.Y));
}

void UROPWidgetLoading::StartAutoProgress(float StartProgress, float TargetProgress, EROPLoadingStage Stage)
{
    bAutoProgress = true;
    AutoProgressTarget = FMath::Clamp(TargetProgress, 0.f, 1.f);
    AutoProgressStage = Stage;
    SetLoadingProgress(StartProgress, Stage);
}

void UROPWidgetLoading::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (bAutoProgress && AutoProgressTarget > LoadingProgress)
    {
        /* 서브시스템 진행 바와 같은 속도로 다가간다 */
        const float Next = LoadingProgress + (AutoProgressTarget - LoadingProgress) * (1.f - FMath::Exp(-InDeltaTime * 1.5f));
        SetLoadingProgress(Next, AutoProgressStage);
    }
}
