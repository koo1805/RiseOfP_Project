// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/HUD/ROPWidgetGauge.h>
#include "ROPWidgetHealthGauge.generated.h"

/**
 * 체력 게이지 (원작 UIW_HUD_Gauge_HP의 부모. 내 HUD, 파티원, 보스 체력바가 같이 쓴다)
 *
 * - 체력 채움은 0.5초에 걸쳐 변하고, 그동안 채움 끝에 밝은 선(FX)이 나타났다 사라진다 (원작 RefreshGauge)
 * - bShowGuardRegain을 켠 인스턴스(내 HUD)는 체력 채움 뒤에 가드 리게인을 그린다.
 *   RegainHP 이미지의 끝 = (체력 + 가드 리게인) / 최대 체력. 원작처럼 바로 바뀐다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetHealthGauge : public UROPWidgetGauge
{
    GENERATED_BODY()

public:
    UROPWidgetHealthGauge(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

#pragma region [Member Functions]
protected:
    virtual bool NeedsPlayerStatus() const override { return bShowGuardRegain || Super::NeedsPlayerStatus(); }
    virtual void BindPlayerStatus(UROPViewModelPlayerStatus& PlayerStatus) override;
    virtual void OnFillChanged() override;
    virtual void OnFillDrawn(float FillWidth) override;

private:
    /* 체력, 최대 체력, 가드 리게인 중 하나가 바뀜 */
    void HandleRegainChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshRegain();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 가드 리게인을 그릴지. 내 체력바 인스턴스에서만 켠다 */
    UPROPERTY(EditAnywhere, Category = "Guard Regain")
    bool bShowGuardRegain = false;

    /* 체력이 변할 때 채움 끝의 밝은 선이 사라지는 시간(초). 원작 0.5 */
    UPROPERTY(EditAnywhere, Category = "Gauge", meta = (ClampMin = "0.01"))
    float FlashTime = 0.5f;

private:
    /* 밝은 선이 나타난 뒤 지난 시간. 음수면 안 보이는 중 */
    float FlashElapsed = -1.f;
#pragma endregion

#pragma region [Widgets]
protected:
    /* 채움 끝의 밝은 선 (UIW_HUD_GaugeFX) */
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> FX;
#pragma endregion
};
