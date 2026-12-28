// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGameHUD.h"
#include <Animation/WidgetAnimation.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelHUDVisibility.h>

void UROPWidgetGameHUD::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetGameHUD::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

void UROPWidgetGameHUD::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelHUDVisibility::StaticClass();
        Context.ContextName = HUDVisibilityViewModelName;
        HUDVisibilityViewModel = Cast<UROPViewModelHUDVisibility>(Collection->FindViewModelInstance(Context));
    }

    if (!HUDVisibilityViewModel)
    {
        return;
    }

    HUDVisibilityViewModel->AddFieldValueChangedDelegate(UROPViewModelHUDVisibility::FFieldNotificationClassDescriptor::HiddenFlags,
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleHiddenFlagsChanged));

    /* 이미 숨김 상태면 맞춘다 (평소에는 꺼져 있다) */
    HandleHiddenFlagsChanged(nullptr, UROPViewModelHUDVisibility::FFieldNotificationClassDescriptor::HiddenFlags);
}

void UROPWidgetGameHUD::UnbindViewModel()
{
    if (HUDVisibilityViewModel)
    {
        HUDVisibilityViewModel->RemoveAllFieldValueChangedDelegates(this);
        HUDVisibilityViewModel = nullptr;
    }
}

void UROPWidgetGameHUD::HandleHiddenFlagsChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    const EROPHUDHiddenFlags NewFlags = HUDVisibilityViewModel ? HUDVisibilityViewModel->GetHiddenFlags() : EROPHUDHiddenFlags::None;
    const EROPHUDHiddenFlags ChangedFlags = NewFlags ^ AppliedHiddenFlags;
    AppliedHiddenFlags = NewFlags;

    if (EnumHasAnyFlags(ChangedFlags, EROPHUDHiddenFlags::Regions))
    {
        PlayHideShow(EnumHasAnyFlags(NewFlags, EROPHUDHiddenFlags::Regions), Ani_HUD_Hide, Ani_HUD_Show);
    }
    if (EnumHasAnyFlags(ChangedFlags, EROPHUDHiddenFlags::Extra))
    {
        PlayHideShow(EnumHasAnyFlags(NewFlags, EROPHUDHiddenFlags::Extra), Ani_HUD_HideExtra, Ani_HUD_ShowExtra);
    }
}

void UROPWidgetGameHUD::PlayHideShow(bool bHidden, UWidgetAnimation* HideAnim, UWidgetAnimation* ShowAnim)
{
    UWidgetAnimation* PlayAnim = bHidden ? HideAnim : ShowAnim;
    UWidgetAnimation* StopAnim = bHidden ? ShowAnim : HideAnim;

    /* 반대 애니메이션이 도중이면 남은 비율만큼 이어서 시작한다 (두 애니메이션은 서로 거꾸로 된 모양) */
    float StartAt = 0.f;
    if (StopAnim && IsAnimationPlaying(StopAnim))
    {
        const float StopLength = StopAnim->GetEndTime() - StopAnim->GetStartTime();
        const float Progress = StopLength > 0.f ? FMath::Clamp((GetAnimationCurrentTime(StopAnim) - StopAnim->GetStartTime()) / StopLength, 0.f, 1.f) : 1.f;
        StopAnimation(StopAnim);
        if (PlayAnim)
        {
            StartAt = PlayAnim->GetStartTime() + (1.f - Progress) * (PlayAnim->GetEndTime() - PlayAnim->GetStartTime());
        }
    }

    if (PlayAnim)
    {
        PlayAnimation(PlayAnim, StartAt);
    }
}
