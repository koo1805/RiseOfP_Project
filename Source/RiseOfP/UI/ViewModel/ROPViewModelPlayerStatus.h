// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelPlayerStatus.generated.h"

/**
 * 플레이어 주요상태에 대한 ViewModel
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelPlayerStatus : public UMVVMViewModelBase
{
	GENERATED_BODY()
	
public:
    // 게이지가 바로 쓰는 비율 (0~1)
    UFUNCTION(BlueprintPure, FieldNotify)
    float GetHealthPercent() const { return MaxHealth > 0.f ? Health / MaxHealth : 0.f; }

    UFUNCTION(BlueprintPure, FieldNotify)
    float GetStaminaPercent() const { return MaxStamina > 0.f ? Stamina / MaxStamina : 0.f; }

    UFUNCTION(BlueprintPure, FieldNotify)
    float GetLegionGaugePercent() const { return MaxLegionGauge > 0.f ? LegionGauge / MaxLegionGauge : 0.f; }

public:
    void SetHealth(float NewValue);
    void SetMaxHealth(float NewValue);
    void SetGuardRegain(float NewValue);
    void SetStamina(float NewValue);
    void SetMaxStamina(float NewValue);
    void SetFable(float NewValue);
    void SetMaxFable(float NewValue);
    void SetLegionGauge(float NewValue);
    void SetMaxLegionGauge(float NewValue);

    float GetHealth() const { return Health; }
    float GetMaxHealth() const { return MaxHealth; }
    float GetGuardRegain() const { return GuardRegain; }
    float GetStamina() const { return Stamina; }
    float GetMaxStamina() const { return MaxStamina; }
    float GetFable() const { return Fable; }
    float GetMaxFable() const { return MaxFable; }
    float GetLegionGauge() const { return LegionGauge; }
    float GetMaxLegionGauge() const { return MaxLegionGauge; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float Health = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float MaxHealth = 0.f;

    // 가드 리게인 (공격하면 되찾을 수 있는 체력. 단위는 체력과 같다)
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float GuardRegain = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float Stamina = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float MaxStamina = 0.f;

    // 페이블 (점수. 칸 = 점수 / UROPAttributeSetPlayer::FablePointsPerUnit, 칸 나누기는 위젯이 한다)
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float Fable = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float MaxFable = 0.f;

    // 리전암 게이지
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float LegionGauge = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float MaxLegionGauge = 0.f;
};
