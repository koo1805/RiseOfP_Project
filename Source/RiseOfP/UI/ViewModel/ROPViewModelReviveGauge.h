// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelReviveGauge.generated.h"

/**
 * 팀 공용 소생 게이지 ViewModel (HUD 소생 게이지 위젯)
 *
 * AROPHUD가 인게임 GameState(AROPGSInGame)의 OnReviveGaugeChanged를 받아 채운다.
 *  - bIsAvailable : 인게임 GameState가 있어 게이지를 쓰는 맵인지 (호텔에서는 false → 위젯 숨김)
 *  - ReviveGauge / MaxReviveGauge, GaugePercent(0~1), GaugeText("120 / 200")
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelReviveGauge : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, FieldNotify)
    float GetGaugePercent() const { return MaxReviveGauge > 0 ? static_cast<float>(ReviveGauge) / MaxReviveGauge : 0.f; }

    UFUNCTION(BlueprintPure, FieldNotify)
    FText GetGaugeText() const;

public:
    void SetIsAvailable(bool bNewValue);
    void SetReviveGauge(int32 NewValue);
    void SetMaxReviveGauge(int32 NewValue);

    bool GetIsAvailable() const { return bIsAvailable; }
    int32 GetReviveGauge() const { return ReviveGauge; }
    int32 GetMaxReviveGauge() const { return MaxReviveGauge; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsAvailable, Setter = SetIsAvailable, meta = (AllowPrivateAccess = "true"))
    bool bIsAvailable = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    int32 ReviveGauge = 0;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    int32 MaxReviveGauge = 0;
};
