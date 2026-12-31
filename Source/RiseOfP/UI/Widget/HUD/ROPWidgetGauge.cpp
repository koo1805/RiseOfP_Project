// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGauge.h"
#include <Components/CanvasPanelSlot.h>
#include <Components/Image.h>
#include <Engine/GameInstance.h>
#include <Kismet/KismetMathLibrary.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelPlayerStatus.h>

void UROPWidgetGauge::NativeConstruct()
{
    Super::NativeConstruct();

    if (bOverrideGradationTint && FX_Gradation)
    {
        FX_Gradation->SetBrushTintColor(GradationTint);
    }

    if (NeedsPlayerStatus())
    {
        FindViewModel();
        if (ViewModel)
        {
            BindPlayerStatus(*ViewModel);
        }
        RefreshLength();
    }
}

void UROPWidgetGauge::NativeDestruct()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }

    Super::NativeDestruct();
}

void UROPWidgetGauge::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (!bTweening)
    {
        return;
    }

    TweenElapsed += InDeltaTime;
    const float Alpha = FillTweenTime > 0.f ? FMath::Min(TweenElapsed / FillTweenTime, 1.f) : 1.f;
    bTweening = Alpha < 1.f;
    DrawFill(bTweening ? UKismetMathLibrary::Ease(TweenStartPercent, TargetPercent, Alpha, EEasingFunc::ExpoOut) : TargetPercent);
}

#pragma region [Fill]
void UROPWidgetGauge::SetFillPercent(float InPercent)
{
    const float NewPercent = FMath::Clamp(InPercent, 0.f, 1.f);
    if (FMath::IsNearlyEqual(TargetPercent, NewPercent))
    {
        return;
    }

    const bool bFirst = TargetPercent < 0.f;
    TargetPercent = NewPercent;
    bTweening = !bFirst && FillTweenTime > 0.f;

    if (bTweening)
    {
        TweenStartPercent = DrawnPercent;
        TweenElapsed = 0.f;
    }
    else
    {
        DrawFill(TargetPercent);
    }

    if (!bFirst)
    {
        OnFillChanged();
    }
}

void UROPWidgetGauge::DrawFill(float InPercent)
{
    DrawnPercent = InPercent;

    const float FillWidth = GetGaugeWidth() * InPercent;
    if (UCanvasPanelSlot* FillSlot = HP ? Cast<UCanvasPanelSlot>(HP->Slot) : nullptr)
    {
        /* 높이는 앵커가 게이지에 맞춘다 (원작도 0을 넣는다) */
        FillSlot->SetSize(FVector2D(FillWidth, 0.f));
    }
    OnFillDrawn(FillWidth);
}

void UROPWidgetGauge::DrawRegain(float EndPercent)
{
    if (!RegainHP)
    {
        return;
    }

    const bool bShow = EndPercent > 0.f;
    if (UCanvasPanelSlot* RegainSlot = bShow ? Cast<UCanvasPanelSlot>(RegainHP->Slot) : nullptr)
    {
        /* 앵커를 늘려 그리므로 게이지의 길이가 달라져도 비율이 맞는다 */
        RegainSlot->SetAnchors(FAnchors(0.f, 0.f, FMath::Min(EndPercent, 1.f), 1.f));
        RegainSlot->SetOffsets(FMargin(0.f));
    }
    RegainHP->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

float UROPWidgetGauge::GetGaugeWidth() const
{
    const UCanvasPanelSlot* GaugeSlot = Cast<UCanvasPanelSlot>(Slot);
    return GaugeSlot ? static_cast<float>(GaugeSlot->GetSize().X) : 0.f;
}
#pragma endregion

#pragma region [Length]
void UROPWidgetGauge::FindViewModel()
{
    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelPlayerStatus::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelPlayerStatus>(Collection->FindViewModelInstance(Context));
    }
}

void UROPWidgetGauge::BindPlayerStatus(UROPViewModelPlayerStatus& PlayerStatus)
{
    using FDescriptor = UROPViewModelPlayerStatus::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleMaxChanged);

    switch (LengthSource)
    {
    case EROPGaugeLengthSource::Health:
        PlayerStatus.AddFieldValueChangedDelegate(FDescriptor::MaxHealth, Delegate);
        break;
    case EROPGaugeLengthSource::Stamina:
        PlayerStatus.AddFieldValueChangedDelegate(FDescriptor::MaxStamina, Delegate);
        break;
    case EROPGaugeLengthSource::LegionGauge:
        PlayerStatus.AddFieldValueChangedDelegate(FDescriptor::MaxLegionGauge, Delegate);
        break;
    default:
        break;
    }
}

void UROPWidgetGauge::HandleMaxChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshLength();
}

void UROPWidgetGauge::RefreshLength()
{
    float MaxValue = 0.f;
    if (ViewModel)
    {
        switch (LengthSource)
        {
        case EROPGaugeLengthSource::Health:
            MaxValue = ViewModel->GetMaxHealth();
            break;
        case EROPGaugeLengthSource::Stamina:
            MaxValue = ViewModel->GetMaxStamina();
            break;
        case EROPGaugeLengthSource::LegionGauge:
            MaxValue = ViewModel->GetMaxLegionGauge();
            break;
        default:
            break;
        }
    }

    /* 값이 아직 없으면 배치한 길이를 그대로 둔다 */
    UCanvasPanelSlot* GaugeSlot = Cast<UCanvasPanelSlot>(Slot);
    if (!GaugeSlot || MaxValue <= 0.f)
    {
        return;
    }

    FVector2D Size = GaugeSlot->GetSize();
    Size.X = MaxValue * PixelsPerPoint;
    GaugeSlot->SetSize(Size);

    /* 길이가 바뀔 때는 연출 없이 지금 비율로 다시 그린다 */
    if (TargetPercent >= 0.f)
    {
        bTweening = false;
        DrawFill(TargetPercent);
    }
}
#pragma endregion
