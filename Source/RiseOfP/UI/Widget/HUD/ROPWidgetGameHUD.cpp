// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGameHUD.h"
#include <Animation/WidgetAnimation.h>

void UROPWidgetGameHUD::SetHUDHidden(bool bHidden)
{
    if (bHUDHidden == bHidden)
    {
        return;
    }
    bHUDHidden = bHidden;

    UWidgetAnimation* PlayAnim = bHidden ? Ani_HUD_Hide.Get() : Ani_HUD_Show.Get();
    UWidgetAnimation* StopAnim = bHidden ? Ani_HUD_Show.Get() : Ani_HUD_Hide.Get();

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
