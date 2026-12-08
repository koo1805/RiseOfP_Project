// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPTargetLockMarkerWidget.generated.h"

class UImage;
class UWidgetAnimation;

/**
 * 타겟잠금 대상 표시 마커 베이스 클래스 (잠근 플레이어 화면에만)
 *
 * 모양은 이 클래스를 상속받은 위젯 블루프린트에서 만든다.
 *   - MarkerImage    : 마커 이미지 (선택, 이름이 같은 Image 위젯이 있으면 연결됨)
 *   - LockOnIntroAnim : 대상이 바뀔 때 재생할 위젯 애니메이션 (선택, 이름이 같은 애니메이션이 있으면 연결됨)
 * 몬스터의 화면 공간 위젯 컴포넌트(AROPMonsterBase::TargetLockMarkerComponent)의 위젯 클래스로 그 블루프린트를 지정한다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPTargetLockMarkerWidget : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* 대상이 바뀌었을 때 나타나는 연출 시작 (LockOnIntroAnim 재생 후 블루프린트 이벤트 호출) */
    void PlayLockOnIntro();

protected:
    virtual void NativeConstruct() override;

    /* 연출을 블루프린트에서 더 꾸미고 싶을 때 사용 */
    UFUNCTION(BlueprintImplementableEvent, Category = "TargetLock", meta = (DisplayName = "On Lock On Intro"))
    void K2_OnLockOnIntro();

protected:
    /* 마커 이미지 */
    UPROPERTY(BlueprintReadOnly, Category = "TargetLock", meta = (BindWidgetOptional))
    TObjectPtr<UImage> MarkerImage;

    /* 대상이 바뀔 때 재생하는 애니메이션 */
    UPROPERTY(Transient, BlueprintReadOnly, Category = "TargetLock", meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> LockOnIntroAnim;
};
