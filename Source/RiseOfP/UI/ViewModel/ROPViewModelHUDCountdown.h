// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include <UI/Defines/ROPUIEnums.h>
#include "ROPViewModelHUDCountdown.generated.h"

/**
 * HUD 남은 시간 카운트다운 ViewModel (HUD 카운트다운 위젯 UIW_HUD_AllDownedTimer)
 *
 * 한 위젯을 상황마다 같이 쓴다. AROPHUD가 로비·인게임 GameState를 보고 어떤 카운트다운인지(CountdownType)와 시간을 채우고,
 * 안내 문구·막대 색 같은 보이는 모습은 위젯이 CountdownType으로 고른다.
 *  - AllDowned   : 전원 기절, 게이지가 남아 서버가 전멸을 기다리는 동안
 *  - ClearReturn : 보스를 잡은 뒤 호텔 귀환 대기
 *  - Departure   : 호텔 로비에서 전원이 별바라기 고리 안에 모여 출발을 기다리는 동안 (지금은 출발 안내 패널이 보여 주므로 쓰지 않는다)
 * 카운트다운 중에는 AROPHUD Tick이 매 틱 RemainingSeconds를 갱신한다.
 *  - bIsCounting : 카운트다운 중인지 (위젯 보이기·숨기기)
 *  - CountdownType : 카운트다운 종류
 *  - RemainingSeconds / TotalSeconds
 *  - RemainingPercent(0~1, 막대), TimeText("00 : 00"), MillisecondText(".000")
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelHUDCountdown : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintPure, FieldNotify)
    float GetRemainingPercent() const { return TotalSeconds > 0.f ? FMath::Clamp(RemainingSeconds / TotalSeconds, 0.f, 1.f) : 0.f; }

    /* 분 : 초 ("00 : 30") */
    UFUNCTION(BlueprintPure, FieldNotify)
    FText GetTimeText() const;

    /* 밀리초 (".250") */
    UFUNCTION(BlueprintPure, FieldNotify)
    FText GetMillisecondText() const;

public:
    void SetIsCounting(bool bNewValue);
    void SetCountdownType(EROPHUDCountdownType NewValue);
    void SetRemainingSeconds(float NewValue);
    void SetTotalSeconds(float NewValue);

    bool GetIsCounting() const { return bIsCounting; }
    EROPHUDCountdownType GetCountdownType() const { return CountdownType; }
    float GetRemainingSeconds() const { return RemainingSeconds; }
    float GetTotalSeconds() const { return TotalSeconds; }

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsCounting, Setter = SetIsCounting, meta = (AllowPrivateAccess = "true"))
    bool bIsCounting = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    EROPHUDCountdownType CountdownType = EROPHUDCountdownType::None;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float RemainingSeconds = 0.f;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter, Setter, meta = (AllowPrivateAccess = "true"))
    float TotalSeconds = 0.f;
};
