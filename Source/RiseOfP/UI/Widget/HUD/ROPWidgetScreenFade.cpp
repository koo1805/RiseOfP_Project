// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetScreenFade.h"
#include <Animation/WidgetAnimation.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelListMenu.h>

void UROPWidgetScreenFade::NativeConstruct()
{
    Super::NativeConstruct();

    if (Ani_MenuDim)
    {
        FWidgetAnimationDynamicEvent FinishedEvent;
        FinishedEvent.BindDynamic(this, &ThisClass::HandleDimInFinished);
        BindToAnimationFinished(Ani_MenuDim, FinishedEvent);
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
        SetVisibility(ESlateVisibility::Collapsed);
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
