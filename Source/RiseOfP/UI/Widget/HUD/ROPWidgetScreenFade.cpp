// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetScreenFade.h"
#include <Animation/WidgetAnimation.h>
#include <Components/Image.h>
#include <Materials/MaterialInstanceDynamic.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>
#include <UI/ViewModel/ROPViewModelScreenFade.h>

void UROPWidgetScreenFade::NativeConstruct()
{
    Super::NativeConstruct();

    if (Ani_MenuDim)
    {
        FWidgetAnimationDynamicEvent FinishedEvent;
        FinishedEvent.BindDynamic(this, &ThisClass::HandleDimInFinished);
        BindToAnimationFinished(Ani_MenuDim, FinishedEvent);
    }

    if (Ani_Blackout_Out)
    {
        FWidgetAnimationDynamicEvent FinishedEvent;
        FinishedEvent.BindDynamic(this, &ThisClass::HandleBlackoutOutFinished);
        BindToAnimationFinished(Ani_Blackout_Out, FinishedEvent);
    }

    if (Ani_Hide)
    {
        FWidgetAnimationDynamicEvent FinishedEvent;
        FinishedEvent.BindDynamic(this, &ThisClass::HandleTravelRevealFinished);
        BindToAnimationFinished(Ani_Hide, FinishedEvent);
    }

    BindViewModel();
}

void UROPWidgetScreenFade::NativeDestruct()
{
    UnbindViewModel();

    if (Ani_MenuDim)
    {
        UnbindAllFromAnimationFinished(Ani_MenuDim);
    }
    if (Ani_Blackout_Out)
    {
        UnbindAllFromAnimationFinished(Ani_Blackout_Out);
    }
    if (Ani_Hide)
    {
        UnbindAllFromAnimationFinished(Ani_Hide);
    }

    Super::NativeDestruct();
}

void UROPWidgetScreenFade::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelListMenu::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelListMenu>(Collection->FindViewModelInstance(Context));

        FMVVMViewModelContext FadeContext;
        FadeContext.ContextClass = UROPViewModelScreenFade::StaticClass();
        FadeContext.ContextName = FadeViewModelName;
        FadeViewModel = Cast<UROPViewModelScreenFade>(Collection->FindViewModelInstance(FadeContext));
    }

    if (FadeViewModel)
    {
        FadeViewModel->AddFieldValueChangedDelegate(UROPViewModelScreenFade::FFieldNotificationClassDescriptor::bBlackout,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleBlackoutChanged));

        FadeViewModel->AddFieldValueChangedDelegate(UROPViewModelScreenFade::FFieldNotificationClassDescriptor::bMenuDimHidden,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleMenuDimHiddenChanged));
        RefreshMenuDimHidden();

        FadeViewModel->AddFieldValueChangedDelegate(UROPViewModelScreenFade::FFieldNotificationClassDescriptor::bTravelCover,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleTravelCoverChanged));

        if (FadeViewModel->GetBlackout())
        {
            ApplyBlackout(true);
        }

        if (FadeViewModel->GetTravelCover())
        {
            ApplyTravelCover(true);
        }
    }

    if (!ViewModel)
    {
        return;
    }

    /* 암전을 보여 주고 끝났다고 알려 줄 위젯이 있음을 알린다 (없으면 ViewModel이 기다리지 않고 메뉴를 연다) */
    ViewModel->AddBackdropView();

    ViewModel->AddFieldValueChangedDelegate(UROPViewModelListMenu::FFieldNotificationClassDescriptor::bBackdropActive,
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleBackdropChanged));

    /* 이미 켜져 있으면 맞춘다 (평소에는 꺼져 있다) */
    if (ViewModel->GetBackdropActive())
    {
        ApplyBackdrop(true);
    }
}

void UROPWidgetScreenFade::UnbindViewModel()
{
    if (FadeViewModel)
    {
        FadeViewModel->RemoveAllFieldValueChangedDelegates(this);
        FadeViewModel = nullptr;
    }

    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveBackdropView();
        ViewModel = nullptr;
    }
}

void UROPWidgetScreenFade::HandleBackdropChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    ApplyBackdrop(ViewModel && ViewModel->GetBackdropActive());
}

void UROPWidgetScreenFade::ApplyBackdrop(bool bActive)
{
    if (bBackdropApplied == bActive)
    {
        return;
    }
    bBackdropApplied = bActive;

    if (bActive)
    {
        /* 화면을 덮되 마우스는 받지 않는다 (메뉴가 받아야 한다) */
        SetVisibility(ESlateVisibility::HitTestInvisible);

        if (Ani_MenuDim)
        {
            bDimInPlaying = true;
            PlayAnimation(Ani_MenuDim, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }
        else
        {
            /* 암전 애니메이션이 없으면 기다릴 것이 없다 */
            bDimInPlaying = true;
            HandleDimInFinished();
        }
    }
    else
    {
        /* 닫을 때는 연출 없이 바로 걷는다 (멈출 때 오는 끝남 알림은 무시되도록 먼저 표시를 내린다) */
        bDimInPlaying = false;
        if (Ani_MenuDim)
        {
            StopAnimation(Ani_MenuDim);
        }
        if (Ani_MenuDim_Out)
        {
            StopAnimation(Ani_MenuDim_Out);
        }

        /* 화면 암전 중이거나 맵 도착 가림막이 있으면 그대로 둔다 */
        if (!bBlackoutApplied && !bTravelCoverApplied && !bTravelRevealPlaying)
        {
            SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UROPWidgetScreenFade::HandleDimInFinished()
{
    /* 메뉴를 닫으며 멈춘 것이면 아무것도 하지 않는다 */
    if (!bBackdropApplied || !bDimInPlaying)
    {
        return;
    }
    bDimInPlaying = false;

    /* 화면이 완전히 검다 → 기다리던 메뉴가 나타난다 */
    if (ViewModel)
    {
        ViewModel->NotifyBackdropReady();
    }

    /* 메뉴가 뜬 채로 배경이 천천히 밝아진다 (알리는 도중에 닫혔으면 재생하지 않는다) */
    if (bBackdropApplied && Ani_MenuDim_Out)
    {
        PlayAnimation(Ani_MenuDim_Out, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
    }
}

void UROPWidgetScreenFade::HandleBlackoutChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    ApplyBlackout(FadeViewModel && FadeViewModel->GetBlackout());
}

void UROPWidgetScreenFade::HandleMenuDimHiddenChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshMenuDimHidden();
}

void UROPWidgetScreenFade::RefreshMenuDimHidden()
{
    const bool bHideDim = FadeViewModel && FadeViewModel->GetMenuDimHidden() && !bBlackoutApplied;
    SetRenderOpacity(bHideDim ? 0.f : 1.f);
}

void UROPWidgetScreenFade::ApplyBlackout(bool bActive)
{
    if (bBlackoutApplied == bActive)
    {
        return;
    }
    bBlackoutApplied = bActive;

    if (bActive)
    {
        /* 화면을 덮되 마우스는 받지 않는다 */
        SetVisibility(ESlateVisibility::HitTestInvisible);
        RefreshMenuDimHidden();

        if (Ani_Blackout_Out)
        {
            StopAnimation(Ani_Blackout_Out);
        }
        if (Ani_Blackout_In)
        {
            PlayAnimation(Ani_Blackout_In, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }
        return;
    }

    if (Ani_Blackout_In)
    {
        StopAnimation(Ani_Blackout_In);
    }
    if (Ani_Blackout_Out)
    {
        PlayAnimation(Ani_Blackout_Out, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
    }
    else
    {
        HandleBlackoutOutFinished();
    }
}

void UROPWidgetScreenFade::HandleBlackoutOutFinished()
{
    RefreshMenuDimHidden();

    /* 다시 암전이 걸렸거나 메뉴 배경, 맵 도착 가림막이 있으면 숨기지 않는다 */
    if (bBlackoutApplied || bBackdropApplied || bTravelCoverApplied || bTravelRevealPlaying)
    {
        return;
    }

    SetVisibility(ESlateVisibility::Collapsed);
}

void UROPWidgetScreenFade::HandleTravelCoverChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    ApplyTravelCover(FadeViewModel && FadeViewModel->GetTravelCover());
}

void UROPWidgetScreenFade::ApplyTravelCover(bool bActive)
{
    if (bTravelCoverApplied == bActive)
    {
        return;
    }
    bTravelCoverApplied = bActive;

    if (bActive)
    {
        /* 로딩 화면 뒤에 깔아 두는 검은 화면. 어두워지는 과정은 보이지 않으므로 빠르게 넘긴다 */
        SetVisibility(ESlateVisibility::HitTestInvisible);
        if (Ani_Blackout_In)
        {
            PlayAnimation(Ani_Blackout_In, 0.f, 1, EUMGSequencePlayMode::Forward, 20.f);
        }
        return;
    }

    if (Ani_Blackout_In)
    {
        StopAnimation(Ani_Blackout_In);
    }

    bTravelRevealPlaying = true;
    SetBrushInverted(true);
    if (Ani_Hide)
    {
        PlayAnimation(Ani_Hide, TravelRevealStartTime, 1, EUMGSequencePlayMode::Forward, TravelRevealSpeed);
    }
    else
    {
        HandleTravelRevealFinished();
    }
}

void UROPWidgetScreenFade::HandleTravelRevealFinished()
{
    if (!bTravelRevealPlaying)
    {
        return;
    }
    bTravelRevealPlaying = false;
    SetBrushInverted(false);

    if (!bBlackoutApplied && !bBackdropApplied && !bTravelCoverApplied)
    {
        SetVisibility(ESlateVisibility::Collapsed);
    }
}

void UROPWidgetScreenFade::SetBrushInverted(bool bInverted)
{
    /* 위젯 애니메이션이 움직이는 것과 같은 동적 머티리얼이다 (없으면 만들어 이미지에 넣는다) */
    if (UMaterialInstanceDynamic* BrushMaterial = D_Black_Center ? D_Black_Center->GetDynamicMaterial() : nullptr)
    {
        BrushMaterial->SetScalarParameterValue(TEXT("Invert_Opacity (not original)"), bInverted ? 1.f : 0.f);
    }
}
