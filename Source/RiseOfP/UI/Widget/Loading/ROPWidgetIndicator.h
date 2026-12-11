// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetIndicator.generated.h"

class UImage;
class UMaterialInstanceDynamic;

/**
 * 저장·처리 중 표시 (원작 UIW_Indicator의 부모).
 *
 * 톱니 회전과 게이지 진행을 위젯 틱에서 직접 돌린다.
 * MoviePlayer 로딩 화면(게임 스레드가 멈춘 맵 로드 중)에서도 Slate 틱은 돌아 위젯 틱이 불리지만,
 * 게임 시간이 멈춰 머티리얼 Time 노드와 재생하지 않은 위젯 애니메이션(원작 Ani_Gear)은 돌지 않는다.
 *  - 톱니 : Img_Gear0/1/2의 렌더 각도 = 경과 시간 × 초당 각도 (원작 Ani_Gear 3초 동안 +180 / +360 / −720도)
 *  - 게이지 : Img_Gauge 동적 머티리얼의 IndicatorTime 파라미터에 경과 시간을 넣는다 (UIM_SaveIndicator_Gauge가 Time 노드 대신 읽음, 속도는 머티리얼 Halo_Speed)
 */
UCLASS()
class RISEOFP_API UROPWidgetIndicator : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void UpdateIndicator();

protected:
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Gear0;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Gear1;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Gear2;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Gauge;

    /* 톱니 초당 회전 각도 (원작 Ani_Gear : 3초에 +180 / +360 / −720도) */
    UPROPERTY(EditAnywhere, Category = "Indicator")
    float Gear0DegreesPerSecond = 60.f;

    UPROPERTY(EditAnywhere, Category = "Indicator")
    float Gear1DegreesPerSecond = 120.f;

    UPROPERTY(EditAnywhere, Category = "Indicator")
    float Gear2DegreesPerSecond = -240.f;

private:
    /* Img_Gauge의 동적 머티리얼 */
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> GaugeMaterial;

    float ElapsedTime = 0.f;
};
