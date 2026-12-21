// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetFableGaugeItem.generated.h"

class UImage;
class UWidgetAnimation;

/**
 * 페이블 게이지 한 칸 (원작 UIW_HUD_Gauge_FrenzyItem의 부모)
 *
 * - Fill : 채움 이미지. 캔버스 슬롯 폭을 (처음 폭 x 비율)로 바꿔서 채운다 (처음 폭 = 위젯에 배치된 폭)
 * - 칸이 가득 차면 Light_Active를 켜고, 비어 있다가 가득 차는 순간 Ani_Effect를 한 번 재생한다
 * - 보이기 / 숨기기는 게이지(UROPWidgetFableGauge)가 정한다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetFableGaugeItem : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;

#pragma region [Member Functions]
public:
    /* 이 칸이 찬 비율 (0 ~ 1) */
    void SetFillRatio(float Ratio);
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 채움 이미지 (캔버스 패널 안) */
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UImage> Fill;

    /* 칸이 가득 찼을 때 켜는 빛 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Light_Active;

    /* 칸이 가득 차는 순간 재생 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Effect;

    /* 칸이 가득 찼을 때 채움 색 (원작 화면 : 덜 찬 칸은 어두운 남색, 가득 찬 칸은 밝은 하늘색. 값은 화면에서 잰 추정)
       덜 찼을 때는 위젯에 배치된 Fill 색을 그대로 쓴다 */
    UPROPERTY(EditAnywhere, Category = "Fable")
    FLinearColor FullFillColor = FLinearColor(0.02f, 0.30f, 0.87f, 1.f);

private:
    /* 채움 이미지의 처음 폭 (가득 찼을 때의 폭) */
    float FullFillWidth = 0.f;

    /* 위젯에 배치된 Fill 색 (덜 찼을 때의 색) */
    FLinearColor PartialFillColor = FLinearColor::White;
    bool bPartialFillColorCached = false;

    /* 마지막으로 넣은 비율 (처음엔 음수 = 아직 없음 -> 첫 값으로는 효과를 재생하지 않는다) */
    float CurrentRatio = -1.f;
#pragma endregion
};
