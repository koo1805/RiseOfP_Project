// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetGauge.generated.h"

class UImage;
class UROPViewModelPlayerStatus;

/* 게이지의 길이를 정하는 최대치 */
UENUM(BlueprintType)
enum class EROPGaugeLengthSource : uint8
{
    None        UMETA(DisplayName = "None (고정 길이)"),
    Health      UMETA(DisplayName = "Max Health"),
    Stamina     UMETA(DisplayName = "Max Stamina"),
    LegionGauge UMETA(DisplayName = "Max Legion Gauge"),
};

/**
 * HUD 게이지 공통 (원작 UIW_HUD_Gauge의 부모. 체력바는 자식 UROPWidgetHealthGauge)
 *
 * - 채움   : SetFillPercent. 위젯 BP의 SetPercent가 부른다 (뷰 바인딩은 SetPercent에 걸려 있다)
 * - 길이   : LengthSource를 정한 인스턴스(내 HUD)는 최대치 x PixelsPerPoint 만큼 길어진다 (원작 UIW_HUD SetLength~).
 *            왼쪽은 그대로 두고 오른쪽으로만 늘어나며, 연출 없이 바로 바뀐다
 * - 그 밖의 인스턴스(파티원, 머리 위, 보스)는 배치한 길이를 그대로 쓴다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGauge : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

#pragma region [Member Functions]
public:
    /* 채움 비율 (0~1). FillTweenTime이 있으면 그 시간에 걸쳐 옮겨 간다 */
    UFUNCTION(BlueprintCallable, Category = "Gauge")
    void SetFillPercent(float InPercent);

    /* 체력 채움 뒤의 리게인 구간을 게이지 길이의 EndPercent(0~1)까지 그린다. 0이면 숨긴다 */
    void DrawRegain(float EndPercent);

protected:
    /* 플레이어 상태 ViewModel의 값이 필요한 인스턴스인지 */
    virtual bool NeedsPlayerStatus() const { return LengthSource != EROPGaugeLengthSource::None; }

    /* 플레이어 상태 ViewModel을 찾은 뒤 필요한 값을 구독한다 */
    virtual void BindPlayerStatus(UROPViewModelPlayerStatus& PlayerStatus);

    /* SetFillPercent로 비율이 바뀜 (처음 넣을 때는 부르지 않는다) */
    virtual void OnFillChanged() {}

    /* 그려진 채움이 바뀜. FillWidth는 채움의 오른쪽 끝(픽셀) */
    virtual void OnFillDrawn(float FillWidth) {}

    UROPViewModelPlayerStatus* GetPlayerStatus() const { return ViewModel; }

private:
    void FindViewModel();

    /* 구독한 최대치가 바뀜 */
    void HandleMaxChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 최대치에 맞춰 길이를 바꾸고 채움을 바로 다시 그린다 */
    void RefreshLength();

    /* 지금 게이지의 길이 (캔버스 슬롯의 폭) */
    float GetGaugeWidth() const;

    void DrawFill(float InPercent);
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 길이를 정하는 최대치. 내 HUD 인스턴스에서만 정한다 */
    UPROPERTY(EditAnywhere, Category = "Gauge")
    EROPGaugeLengthSource LengthSource = EROPGaugeLengthSource::None;

    /* 최대치 1당 길이(픽셀). 원작 UIDT_UISetting : 체력 1.0, 스태미나 1.85, 리전암 1.0 */
    UPROPERTY(EditAnywhere, Category = "Gauge", meta = (ClampMin = "0.0"))
    float PixelsPerPoint = 1.f;

    /* 채움이 옮겨 가는 시간(초). 0이면 바로. 원작 : 체력 0.5, 스태미나 0, 리전암 0.3 */
    UPROPERTY(EditAnywhere, Category = "Gauge", meta = (ClampMin = "0.0"))
    float FillTweenTime = 0.f;

    /* 채움 끝의 밝은 그라데이션 색을 바꿀지 */
    UPROPERTY(EditAnywhere, Category = "Gauge", meta = (InlineEditConditionToggle))
    bool bOverrideGradationTint = false;

    UPROPERTY(EditAnywhere, Category = "Gauge", meta = (EditCondition = "bOverrideGradationTint"))
    FLinearColor GradationTint = FLinearColor::White;

    /* 전역 컬렉션에서 플레이어 상태 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::PlayerStatusViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Gauge")
    FName ViewModelName = TEXT("PlayerStatus");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelPlayerStatus> ViewModel;

    /* 목표 비율과 지금 그려진 비율. 목표가 음수면 아직 값을 받지 않은 것 */
    float TargetPercent = -1.f;
    float DrawnPercent = 0.f;

    /* 옮겨 가기 시작한 비율과 지난 시간 */
    float TweenStartPercent = 0.f;
    float TweenElapsed = 0.f;
    bool bTweening = false;
#pragma endregion

#pragma region [Widgets]
protected:
    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> HP;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> RegainHP;

    UPROPERTY(BlueprintReadOnly, meta = (BindWidgetOptional))
    TObjectPtr<UImage> FX_Gradation;
#pragma endregion
};
