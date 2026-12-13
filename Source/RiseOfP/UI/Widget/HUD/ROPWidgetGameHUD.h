// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetGameHUD.generated.h"

class UWidgetAnimation;

/**
 * MainGame HUD Widget Base 클래스
 *
 * HUD 숨김·표시 : 원작은 기절·사망 때 HUD 구역(게이지, 무기 등)이 화면 바깥으로 밀려나며 흐려졌다가
 * 다시 들어왔다 (원작은 C++ 트윈 StartTweenHUD, 위젯 애니메이션 없음).
 * 여기서는 위젯 BP의 애니메이션 Ani_HUD_Hide / Ani_HUD_Show로 재생한다 (없으면 아무것도 하지 않음).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGameHUD : public UROPUserWidget
{
	GENERATED_BODY()

public:
    /* HUD 구역을 숨기거나 다시 보인다. 같은 상태면 무시. 반대 애니메이션이 재생 중이면 멈추고 그 자리에서 이어서 재생 */
    UFUNCTION(BlueprintCallable, Category = "HUD")
    void SetHUDHidden(bool bHidden);

    UFUNCTION(BlueprintPure, Category = "HUD")
    bool IsHUDHidden() const { return bHUDHidden; }

    /**
     * 전멸 (인게임 단계가 Wiped가 됨, 판마다 한 번). ReturnDelay 뒤 서버가 호텔로 이동시킨다.
     * BP : 사망 화면(UIW_Alert_Death) 재생 → 이동 직전 검은 화면 페이드
     */
    UFUNCTION(BlueprintImplementableEvent, Category = "HUD|Wipe")
    void OnWipeStarted(float ReturnDelay);

    /* 남은 시간 카운트다운(전원 기절 → 전멸, 클리어 → 호텔 귀환)은 이벤트가 아니라 뷰모델 UROPViewModelHUDCountdown("HUDCountdown")으로 표시한다 */

protected:
    /* 숨김 : 각 구역이 바깥으로 밀려나며 흐려짐 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_HUD_Hide;

    /* 표시 : 바깥에서 들어오며 선명해짐 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_HUD_Show;

private:
    bool bHUDHidden = false;
};
