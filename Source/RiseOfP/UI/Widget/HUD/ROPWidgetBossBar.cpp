// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetBossBar.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Components/CanvasPanelSlot.h>
#include <Animation/WidgetAnimation.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelBossStatus.h>
#include <UI/Widget/HUD/ROPWidgetGauge.h>
#include <GlobalDefines/ROPLogDefines.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPWidgetBossBar)

void UROPWidgetBossBar::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetBossBar::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

#pragma region [Member Functions]
void UROPWidgetBossBar::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelBossStatus::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelBossStatus>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Boss status viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        RefreshDamage();
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    using FDescriptor = UROPViewModelBossStatus::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsVisible, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::BossName, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::GetHealthPercent, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::HealthRegain, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::DealtDamage, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 꺼져 있으므로 연출 없이 숨긴다. 이미 켜져 있으면 연출 없이 보인다) */
    RefreshName();
    RefreshGauge();
    RefreshDamage();

    bShown = ViewModel->GetIsVisible();
    SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UROPWidgetBossBar::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetBossBar::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelBossStatus::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsVisible)
    {
        RefreshVisible();
    }
    else if (FieldId == FDescriptor::BossName)
    {
        RefreshName();
    }
    else if (FieldId == FDescriptor::GetHealthPercent || FieldId == FDescriptor::HealthRegain)
    {
        RefreshGauge();
    }
    else if (FieldId == FDescriptor::DealtDamage)
    {
        RefreshDamage();
    }
}

void UROPWidgetBossBar::RefreshVisible()
{
    const bool bNewShown = ViewModel && ViewModel->GetIsVisible();
    if (bShown == bNewShown)
    {
        return;
    }
    bShown = bNewShown;

    if (bShown)
    {
        /* 숨겨져 있는 동안 바뀐 값이 있을 수 있다 */
        RefreshName();
        RefreshGauge();
        RefreshDamage();

        SetVisibility(ESlateVisibility::HitTestInvisible);
        if (Ani_Construct)
        {
            PlayAnimation(Ani_Construct);
        }
    }
    else
    {
        if (Ani_Construct)
        {
            StopAnimation(Ani_Construct);
        }
        SetVisibility(ESlateVisibility::Collapsed);
    }

    OnBossBarVisibleChanged(bShown);
}

void UROPWidgetBossBar::RefreshName()
{
    if (Text_MobName && ViewModel)
    {
        Text_MobName->SetText(ViewModel->GetBossName());
    }
}

void UROPWidgetBossBar::RefreshGauge()
{
    if (!Gauge || !ViewModel)
    {
        return;
    }

    /* 게이지 채움 = 게이지 안 "HP" 이미지의 폭 (머리 위 체력바와 같은 방식) */
    if (const UImage* Fill = Cast<UImage>(Gauge->GetWidgetFromName(TEXT("HP"))))
    {
        if (UCanvasPanelSlot* FillSlot = Cast<UCanvasPanelSlot>(Fill->Slot))
        {
            FVector2D Size = FillSlot->GetSize();
            Size.X = GaugeWidth * ViewModel->GetHealthPercent();
            FillSlot->SetSize(Size);
        }
    }

    /* 한동안 맞지 않으면 되찾는 구간 */
    if (UROPWidgetGauge* RegainGauge = Cast<UROPWidgetGauge>(Gauge))
    {
        const float Regain = ViewModel->GetHealthRegain();
        const float MaxHealth = ViewModel->GetMaxHealth();
        RegainGauge->DrawRegain(Regain > 0.f && MaxHealth > 0.f ? (ViewModel->GetHealth() + Regain) / MaxHealth : 0.f);
    }
}

void UROPWidgetBossBar::RefreshDamage()
{
    if (!Text_MobDamage)
    {
        return;
    }

    const float DealtDamage = ViewModel ? ViewModel->GetDealtDamage() : 0.f;
    if (DealtDamage <= 0.f)
    {
        Text_MobDamage->SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    /* 천 단위 쉼표 (원작 표시 예 "99,999") */
    Text_MobDamage->SetText(FText::AsNumber(FMath::RoundToInt(DealtDamage)));
    Text_MobDamage->SetVisibility(ESlateVisibility::HitTestInvisible);
}
#pragma endregion
