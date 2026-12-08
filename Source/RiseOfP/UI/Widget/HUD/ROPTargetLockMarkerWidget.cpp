// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPTargetLockMarkerWidget.h"
#include <Animation/WidgetAnimation.h>
#include <Components/Image.h>

void UROPTargetLockMarkerWidget::NativeConstruct()
{
    Super::NativeConstruct();

    /* 마커는 입력을 받지 않는다 */
    SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UROPTargetLockMarkerWidget::PlayLockOnIntro()
{
    if (LockOnIntroAnim)
    {
        PlayAnimation(LockOnIntroAnim);
    }

    K2_OnLockOnIntro();
}
