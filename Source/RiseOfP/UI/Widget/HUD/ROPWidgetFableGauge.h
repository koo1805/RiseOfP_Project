// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetFableGauge.generated.h"

class UROPViewModelPlayerStatus;
class UROPWidgetFableGaugeItem;

/**
 * 페이블 게이지 (원작 UIW_HUD_Gauge_Frenzy의 부모. 메인 HUD 왼쪽 위, 스태미나 아래)
 *
 * - 칸 위젯 : UnitPrefix + 번호(Unit_0 ~ Unit_5) 이름의 UROPWidgetFableGaugeItem을 찾는다
 * - 최대 칸 수(MaxFable / 칸 점수)만큼 칸을 보이고 나머지는 숨긴다
 * - 칸 i의 비율 = (Fable - i x 칸 점수) / 칸 점수 (0 ~ 1)
 * - 값은 플레이어 상태 ViewModel(UROPViewModelPlayerStatus)의 Fable / MaxFable.
 *   ViewModel은 전역 컬렉션에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetFableGauge : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
private:
    void CollectUnits();
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel의 Fable / MaxFable이 바뀜 */
    void HandleFableChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 지금 값으로 칸을 다시 그린다 */
    void Refresh();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 전역 컬렉션에서 플레이어 상태 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::PlayerStatusViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Fable")
    FName ViewModelName = TEXT("PlayerStatus");

    /* 칸 위젯 이름 앞부분 */
    UPROPERTY(EditDefaultsOnly, Category = "Fable")
    FString UnitPrefix = TEXT("Unit_");

    /* 찾을 칸 위젯 수 (원작 6) */
    UPROPERTY(EditDefaultsOnly, Category = "Fable", meta = (ClampMin = "1"))
    int32 MaxUnitWidgets = 6;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelPlayerStatus> ViewModel;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPWidgetFableGaugeItem>> Units;
#pragma endregion
};
