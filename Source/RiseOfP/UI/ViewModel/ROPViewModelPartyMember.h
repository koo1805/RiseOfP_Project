// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelPartyMember.generated.h"

/**
 * 파티원 한 칸의 ViewModel (HUD 왼쪽 UIW_HelpMate)
 *
 * AROPHUD가 자기를 뺀 파티원 수만큼(칸 순서 = PlayerId 순) 채운다. 칸이 비면 bIsAvailable = false.
 *  - MemberName    : PlayerState 이름
 *  - HealthPercent : 체력 비율 (0~1, 그 PlayerState ASC의 Health / MaxHealth)
 *  - bIsDowned     : 기절 중 (AROPPlayerState::LifeState, 서버가 복제)
 *  - bIsDead       : 사망
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelPartyMember : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, FieldNotify)
    float GetHealthPercent() const { return MaxHealth > 0.f ? FMath::Clamp(Health / MaxHealth, 0.f, 1.f) : 0.f; }

public:
    void SetIsAvailable(bool bNewValue);
    void SetMemberName(const FText& NewValue);
    void SetHealth(float NewValue);
    void SetMaxHealth(float NewValue);
    void SetIsDowned(bool bNewValue);
    void SetIsDead(bool bNewValue);

    bool GetIsAvailable() const { return bIsAvailable; }
    FText GetMemberName() const { return MemberName; }
    float GetHealth() const { return Health; }
    float GetMaxHealth() const { return MaxHealth; }
    bool GetIsDowned() const { return bIsDowned; }
    bool GetIsDead() const { return bIsDead; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsAvailable, Setter = SetIsAvailable, meta = (AllowPrivateAccess = "true"))
    bool bIsAvailable = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    FText MemberName;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float Health = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float MaxHealth = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsDowned, Setter = SetIsDowned, meta = (AllowPrivateAccess = "true"))
    bool bIsDowned = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsDead, Setter = SetIsDead, meta = (AllowPrivateAccess = "true"))
    bool bIsDead = false;
};
