// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include <UI/Defines/ROPUIEnums.h>
#include "ROPWidgetGameHUD.generated.h"

class UROPViewModelHUDVisibility;
class UWidgetAnimation;

/**
 * MainGame HUD Widget Base 클래스
 *
 * HUD 숨김·표시 : HUD 숨김 ViewModel(UROPViewModelHUDVisibility)의 View.
 * 원작은 기절·사망 때 HUD 구역(게이지, 무기 등)이 화면 바깥으로 밀려나며 흐려졌다가
 * 다시 들어왔다 (원작은 C++ 트윈 StartTweenHUD, 위젯 애니메이션 없음).
 * 여기서는 위젯 BP의 애니메이션으로 재생한다 (없으면 아무것도 하지 않음).
 * ViewModel의 HiddenFlags(EROPHUDHiddenFlags)에서 바뀐 비트마다 그 부분의 애니메이션 쌍을 재생한다.
 *  - Regions → Ani_HUD_Hide / Ani_HUD_Show            : HUD 구역
 *  - Extra   → Ani_HUD_HideExtra / Ani_HUD_ShowExtra  : 평소 숨김에서도 남는 것 (파티원 체력바, 소생 게이지)
 * ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 HUDVisibilityViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGameHUD : public UROPUserWidget
{
	GENERATED_BODY()

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

public:
    /**
     * 전멸 (인게임 단계가 Wiped가 됨, 판마다 한 번). ReturnDelay 뒤 서버가 호텔로 이동시킨다.
     * BP : 사망 화면(UIW_Alert_Death) 재생 → 이동 직전 검은 화면 페이드
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Wipe")
    void OnWipeStarted(float ReturnDelay);

    /* 남은 시간 카운트다운(전원 기절 → 전멸, 클리어 → 호텔 귀환)은 이벤트가 아니라 뷰모델 UROPViewModelHUDCountdown("HUDCountdown")으로 표시한다 */

private:
    /* 전역 컬렉션에서 HUD 숨김 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel의 HiddenFlags가 바뀜 → 바뀐 부분만 애니메이션을 재생한다 */
    void HandleHiddenFlagsChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 숨김(또는 표시) 애니메이션을 재생한다. 반대 애니메이션이 재생 중이면 멈추고 그 자리에서 이어서 재생 */
    void PlayHideShow(bool bHidden, UWidgetAnimation* HideAnim, UWidgetAnimation* ShowAnim);

protected:
    /* 숨김 : 각 구역이 바깥으로 밀려나며 흐려짐 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_HUD_Hide;

    /* 표시 : 바깥에서 들어오며 선명해짐 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_HUD_Show;

    /* 전부 숨김 : 파티원 체력바·소생 게이지가 흐려짐 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_HUD_HideExtra;

    /* 전부 숨김 해제 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_HUD_ShowExtra;

private:
    /* 전역 컬렉션에서 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::HUDVisibilityViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "HUD")
    FName HUDVisibilityViewModelName = TEXT("HUDVisibility");

    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelHUDVisibility> HUDVisibilityViewModel;

    /* 지금 화면에 반영한 상태 */
    EROPHUDHiddenFlags AppliedHiddenFlags = EROPHUDHiddenFlags::None;
};
