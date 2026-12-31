// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelBossStatus.generated.h"

/**
 * 보스 상태 ViewModel (화면 아래 가운데의 보스 체력바)
 *
 * 채우는 쪽 : AROPHUD (인게임 GameState의 현재 보스를 구독하고, 그 보스 ASC의 체력 변화를 넣는다)
 * 보는 쪽   : 보스 체력바 위젯
 *
 *  - bIsVisible : 체력바를 보일지 (보스가 깨어난 뒤 ~ 클리어 전)
 *  - BossName   : 보스 이름 (몬스터의 표시 이름)
 *  - Health / MaxHealth : 보스 체력. 페이즈가 바뀌면 새 보스의 값으로 바뀐다
 *  - DealtDamage : 내가 보스에게 준 피해 누적 (0이면 숫자를 숨긴다. 합산과 시간 만료는 AROPHUD가 한다)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelBossStatus : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 체력 비율 (0~1, 게이지) */
    UFUNCTION(BlueprintPure, FieldNotify)
    float GetHealthPercent() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }

public:
    void SetIsVisible(bool bNewValue);
    void SetBossName(const FText& NewValue);
    void SetHealth(float NewValue);
    void SetMaxHealth(float NewValue);
    void SetHealthRegain(float NewValue);
    void SetDealtDamage(float NewValue);

    bool GetIsVisible() const { return bIsVisible; }
    const FText& GetBossName() const { return BossName; }
    float GetHealth() const { return Health; }
    float GetMaxHealth() const { return MaxHealth; }
    float GetHealthRegain() const { return HealthRegain; }
    float GetDealtDamage() const { return DealtDamage; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsVisible, meta = (AllowPrivateAccess = "true"))
    bool bIsVisible = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetBossName, meta = (AllowPrivateAccess = "true"))
    FText BossName;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetHealth, meta = (AllowPrivateAccess = "true"))
    float Health = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetMaxHealth, meta = (AllowPrivateAccess = "true"))
    float MaxHealth = 0.f;

    /* 한동안 맞지 않으면 되찾는 체력 (체력 뒤의 갈색 구간) */
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetHealthRegain, meta = (AllowPrivateAccess = "true"))
    float HealthRegain = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetDealtDamage, meta = (AllowPrivateAccess = "true"))
    float DealtDamage = 0.f;
};
