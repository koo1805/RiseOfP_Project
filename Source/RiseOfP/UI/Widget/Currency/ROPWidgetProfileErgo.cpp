#include "ROPWidgetProfileErgo.h"
#include <Components/TextBlock.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelCurrency.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPWidgetProfileErgo::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (const FName& PartName : UnusedWidgetNames)
    {
        if (UWidget* Part = GetWidgetFromName(PartName))
        {
            Part->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
    
    HideChange();
}

void UROPWidgetProfileErgo::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetProfileErgo::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

void UROPWidgetProfileErgo::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
    Super::NativeTick(MyGeometry, InDeltaTime);

    if (ShownChange != 0)
    {
        UpdateChange();
    }
}

void UROPWidgetProfileErgo::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelCurrency::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelCurrency>(Collection->FindViewModelInstance(Context));
    }

    if (ViewModel)
    {
        ViewModel->AddFieldValueChangedDelegate(
            UROPViewModelCurrency::FFieldNotificationClassDescriptor::Ergo,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleErgoChanged));
        
        ViewModel->OnErgoDelta.AddUObject(this, &ThisClass::HandleErgoDelta);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("Currency viewmodel [%s] not found. Widget[%s]"), *ViewModelName.ToString(), *GetName());
    }

    RefreshErgo();
}

void UROPWidgetProfileErgo::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->OnErgoDelta.RemoveAll(this);
        ViewModel = nullptr;
    }

    HideChange();
}

void UROPWidgetProfileErgo::HandleErgoChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshErgo();
}

void UROPWidgetProfileErgo::RefreshErgo()
{
    if (Text_Value)
    {
        /* 천 단위 구분 (예 : 12,345) */
        Text_Value->SetText(FText::AsNumber(ViewModel ? ViewModel->GetErgo() : 0));
    }
}

void UROPWidgetProfileErgo::HandleErgoDelta(int32 Delta)
{
    if (!Text_Change || Delta == 0)
    {
        return;
    }

    const double Now = GetNow();
    const double Elapsed = Now - ChangeStartTime;
    const bool bShowing = ShownChange != 0 && Elapsed < ChangeShowTime + ChangeHoldTime + ChangeHideTime;

    if (bShowing && (ShownChange > 0) == (Delta > 0))
    {
        /* 표시 중이면 합산하고 유지 시간만 다시 센다 (나타나는 중이면 그대로 이어 간다) */
        ShownChange += Delta;
        ChangeStartTime = Now - FMath::Min(Elapsed, static_cast<double>(ChangeShowTime));
    }
    else
    {
        ShownChange = Delta;
        ChangeStartTime = Now;
    }

    /* 부호와 천 단위 구분 (예 : +1,400) */
    const FNumberFormattingOptions Options = FNumberFormattingOptions().SetAlwaysSign(true);
    Text_Change->SetText(FText::AsNumber(ShownChange, &Options));
    Text_Change->SetColorAndOpacity(FSlateColor(ShownChange > 0 ? PositiveColor : NegativeColor));
    Text_Change->SetVisibility(ESlateVisibility::HitTestInvisible);

    UpdateChange();
}

void UROPWidgetProfileErgo::UpdateChange()
{
    if (!Text_Change)
    {
        return;
    }

    const float Elapsed = static_cast<float>(GetNow() - ChangeStartTime);
    const float HideStart = ChangeShowTime + ChangeHoldTime;
    if (Elapsed >= HideStart + ChangeHideTime)
    {
        HideChange();
        return;
    }

    const float ShowAlpha = FMath::Clamp(Elapsed / FMath::Max(ChangeShowTime, 0.01f), 0.f, 1.f);
    const float HideAlpha = FMath::Clamp((Elapsed - HideStart) / FMath::Max(ChangeHideTime, 0.01f), 0.f, 1.f);
    const float Eased = FMath::InterpEaseOut(0.f, 1.f, ShowAlpha, 3.f);

    Text_Change->SetRenderTranslation(ChangeOffset * Eased);
    Text_Change->SetRenderOpacity(Eased * (1.f - HideAlpha));
}

void UROPWidgetProfileErgo::HideChange()
{
    ShownChange = 0;

    if (Text_Change)
    {
        Text_Change->SetVisibility(ESlateVisibility::Collapsed);
    }
}

double UROPWidgetProfileErgo::GetNow() const
{
    const UWorld* World = GetWorld();
    return World ? World->GetRealTimeSeconds() : 0.0;
}
