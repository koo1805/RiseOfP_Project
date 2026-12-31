// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetHealthGauge.h"
#include <Components/CanvasPanelSlot.h>
#include <Components/Image.h>
#include <UI/ViewModel/ROPViewModelPlayerStatus.h>

UROPWidgetHealthGauge::UROPWidgetHealthGauge(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    FillTweenTime = 0.5f;
}

void UROPWidgetHealthGauge::NativeConstruct()
{
    if (FX)
    {
        /* 밝은 선은 FX 전체의 투명도로 켜고 끈다. 안쪽 이미지는 기본이 투명이라 보이게 해 둔다 */
        if (UWidget* Line = FX->GetWidgetFromName(TEXT("FX")))
        {
            Line->SetRenderOpacity(1.f);
        }
        FX->SetRenderOpacity(0.f);
    }

    Super::NativeConstruct();

    RefreshRegain();
}

void UROPWidgetHealthGauge::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (FlashElapsed < 0.f || !FX)
    {
        return;
    }

    /* 1 -> 0, 처음에는 천천히 (원작 EaseIn 2) */
    FlashElapsed += InDeltaTime;
    const float Alpha = FMath::Clamp(FlashElapsed / FlashTime, 0.f, 1.f);
    FX->SetRenderOpacity(1.f - Alpha * Alpha);
    if (Alpha >= 1.f)
    {
        FlashElapsed = -1.f;
    }
}

void UROPWidgetHealthGauge::OnFillChanged()
{
    FlashElapsed = 0.f;
}

void UROPWidgetHealthGauge::OnFillDrawn(float FillWidth)
{
    if (UCanvasPanelSlot* FXSlot = FX ? Cast<UCanvasPanelSlot>(FX->Slot) : nullptr)
    {
        FXSlot->SetPosition(FVector2D(FillWidth, 0.f));
    }
}

#pragma region [Guard Regain]
void UROPWidgetHealthGauge::BindPlayerStatus(UROPViewModelPlayerStatus& PlayerStatus)
{
    Super::BindPlayerStatus(PlayerStatus);

    if (bShowGuardRegain)
    {
        using FDescriptor = UROPViewModelPlayerStatus::FFieldNotificationClassDescriptor;
        const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleRegainChanged);
        PlayerStatus.AddFieldValueChangedDelegate(FDescriptor::Health, Delegate);
        PlayerStatus.AddFieldValueChangedDelegate(FDescriptor::MaxHealth, Delegate);
        PlayerStatus.AddFieldValueChangedDelegate(FDescriptor::GuardRegain, Delegate);
    }
}

void UROPWidgetHealthGauge::HandleRegainChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshRegain();
}

void UROPWidgetHealthGauge::RefreshRegain()
{
    /* 꺼져 있는 인스턴스는 다른 곳(보스 체력바)에서 직접 그린다 */
    const UROPViewModelPlayerStatus* PlayerStatus = bShowGuardRegain ? GetPlayerStatus() : nullptr;
    const float MaxHealth = PlayerStatus ? PlayerStatus->GetMaxHealth() : 0.f;
    const bool bShow = MaxHealth > 0.f && PlayerStatus->GetGuardRegain() > 0.f;
    DrawRegain(bShow ? (PlayerStatus->GetHealth() + PlayerStatus->GetGuardRegain()) / MaxHealth : 0.f);
}
#pragma endregion
