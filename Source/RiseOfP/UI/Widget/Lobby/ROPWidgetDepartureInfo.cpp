// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetDepartureInfo.h"
#include <Components/Image.h>
#include <Components/TextBlock.h>
#include <Components/ProgressBar.h>
#include <Animation/WidgetAnimation.h>
#include <Engine/GameInstance.h>
#include <Engine/Texture2D.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelDepartureInfo.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPWidgetDepartureInfo::NativeConstruct()
{
    Super::NativeConstruct();

    if (Ani_Hide)
    {
        FWidgetAnimationDynamicEvent HideFinished;
        HideFinished.BindDynamic(this, &ThisClass::HandleHideAnimationFinished);
        BindToAnimationFinished(Ani_Hide, HideFinished);
    }

    BindViewModel();
}

void UROPWidgetDepartureInfo::NativeDestruct()
{
    UnbindViewModel();

    if (Ani_Hide)
    {
        UnbindAllFromAnimationFinished(Ani_Hide);
    }

    Super::NativeDestruct();
}

void UROPWidgetDepartureInfo::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelDepartureInfo::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelDepartureInfo>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Departure info viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    using FDescriptor = UROPViewModelDepartureInfo::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsActive, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::DestinationName, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::PreviewImage, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::GatheredCount, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::PlayerCount, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsCounting, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::RemainingSeconds, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 꺼져 있으므로 연출 없이 숨긴다) */
    RefreshDestination();
    RefreshHeadcount();
    RefreshCounting();
    RefreshCountdown();

    bShown = ViewModel->GetIsActive();
    SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UROPWidgetDepartureInfo::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetDepartureInfo::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelDepartureInfo::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsActive)
    {
        RefreshActive();
    }
    else if (FieldId == FDescriptor::DestinationName || FieldId == FDescriptor::PreviewImage)
    {
        RefreshDestination();
    }
    else if (FieldId == FDescriptor::GatheredCount || FieldId == FDescriptor::PlayerCount)
    {
        RefreshHeadcount();
    }
    else if (FieldId == FDescriptor::bIsCounting)
    {
        RefreshCounting();
    }
    else if (FieldId == FDescriptor::RemainingSeconds)
    {
        RefreshCountdown();
    }
}

void UROPWidgetDepartureInfo::RefreshActive()
{
    const bool bIsActive = ViewModel && ViewModel->GetIsActive();
    if (bShown == bIsActive)
    {
        return;
    }
    bShown = bIsActive;

    if (bIsActive)
    {
        if (Ani_Hide)
        {
            StopAnimation(Ani_Hide);
        }

        SetVisibility(ESlateVisibility::HitTestInvisible);
        if (Ani_Show)
        {
            PlayAnimation(Ani_Show, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }
    }
    else
    {
        if (Ani_Show)
        {
            StopAnimation(Ani_Show);
        }

        /* 사라지는 연출이 있으면 끝난 뒤에 숨긴다 (HandleHideAnimationFinished) */
        if (Ani_Hide)
        {
            PlayAnimation(Ani_Hide, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }
        else
        {
            SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    OnDepartureInfoActiveChanged(bIsActive);
}

void UROPWidgetDepartureInfo::RefreshDestination()
{
    if (!ViewModel)
    {
        return;
    }

    if (Text_Destination)
    {
        Text_Destination->SetText(ViewModel->GetDestinationName());
    }

    if (Img_Preview)
    {
        /* 그림이 없으면 이전 지역의 그림이 남지 않게 숨긴다 */
        UTexture2D* PreviewTexture = ViewModel->GetPreviewImage().LoadSynchronous();
        if (PreviewTexture)
        {
            /* 그림 원래 크기를 기준 크기로 쓴다 (위젯 BP의 ScaleBox가 가로세로 비율을 지키며 상자를 채운다) */
            Img_Preview->SetBrushFromTexture(PreviewTexture, true);
        }
        Img_Preview->SetVisibility(PreviewTexture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
    }
}

void UROPWidgetDepartureInfo::RefreshHeadcount()
{
    if (!ViewModel || !Text_Headcount)
    {
        return;
    }

    const int32 GatheredCount = ViewModel->GetGatheredCount();
    const int32 PlayerCount = ViewModel->GetPlayerCount();

    FFormatNamedArguments Arguments;
    Arguments.Add(TEXT("Gathered"), FText::AsNumber(GatheredCount));
    Arguments.Add(TEXT("Total"), FText::AsNumber(PlayerCount));
    Text_Headcount->SetText(FText::Format(HeadcountFormat, Arguments));

    const bool bAllGathered = PlayerCount > 0 && GatheredCount >= PlayerCount;
    Text_Headcount->SetColorAndOpacity(FSlateColor(bAllGathered ? HeadcountReadyColor : HeadcountWaitingColor));
}

void UROPWidgetDepartureInfo::RefreshCounting()
{
    const bool bIsCounting = ViewModel && ViewModel->GetIsCounting();

    if (Group_Countdown)
    {
        Group_Countdown->SetVisibility(bIsCounting ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }

    OnDepartureCountingChanged(bIsCounting);
}

void UROPWidgetDepartureInfo::RefreshCountdown()
{
    if (!ViewModel)
    {
        return;
    }

    if (Text_Countdown)
    {
        /* 분 : 초 ("00 : 04"). 0.1초 남았을 때 "00 : 00"으로 보이지 않게 올림한다 */
        const int32 TotalSeconds = FMath::CeilToInt32(FMath::Max(0.f, ViewModel->GetRemainingSeconds()));
        Text_Countdown->SetText(FText::FromString(FString::Printf(TEXT("%02d : %02d"), TotalSeconds / 60, TotalSeconds % 60)));
    }

    if (Bar_Countdown)
    {
        Bar_Countdown->SetPercent(ViewModel->GetRemainingPercent());
    }
}

void UROPWidgetDepartureInfo::HandleHideAnimationFinished()
{
    /* 사라지는 도중에 다시 켜졌으면 숨기지 않는다 */
    if (!bShown)
    {
        SetVisibility(ESlateVisibility::Collapsed);
    }
}
