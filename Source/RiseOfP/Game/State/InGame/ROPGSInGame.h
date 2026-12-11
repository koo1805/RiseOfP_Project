// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGSInGame.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnInGamePhaseChanged, EROPInGamePhase, NewPhase, EROPInGamePhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnArrivalCountChanged, int32, NumArrived, int32, NumExpected);

/**
 * 인게임(원정) GameState. 진행 단계와 입장 대기 인원을 모든 머신에 복제한다.
 * (공용 소생 게이지는 다음 단계에서 여기에 추가)
 */
UCLASS()
class RISEOFP_API AROPGSInGame : public AROPGameStateBase
{
    GENERATED_BODY()

public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /* 서버 전용(GameMode가 호출). */
    void SetInGamePhase(EROPInGamePhase NewPhase);
    void SetArrivalCount(int32 NewNumArrived, int32 NewNumExpected);

    UFUNCTION(BlueprintPure, Category = "InGame")
    EROPInGamePhase GetInGamePhase() const { return InGamePhase; }

    /* 현재 단계가 시작된 서버 월드 시각(초). 로딩 화면의 남은 대기 시간 표시 등에 사용. */
    UFUNCTION(BlueprintPure, Category = "InGame")
    double GetPhaseStartServerTime() const { return PhaseStartServerTime; }

    UFUNCTION(BlueprintPure, Category = "InGame")
    int32 GetNumArrivedPlayers() const { return NumArrivedPlayers; }

    UFUNCTION(BlueprintPure, Category = "InGame")
    int32 GetNumExpectedPlayers() const { return NumExpectedPlayers; }

    /* 서버·모든 클라이언트에서 호출. */
    UPROPERTY(BlueprintAssignable, Category = "InGame")
    FROPOnInGamePhaseChanged OnInGamePhaseChanged;

    UPROPERTY(BlueprintAssignable, Category = "InGame")
    FROPOnArrivalCountChanged OnArrivalCountChanged;

    /*
     * 시험용 콘솔 명령 (개발 빌드 전용). 입력한 머신이 가진 값을 출력한다.
     * 클라이언트에서 그냥 입력하면 복제된 값, "ServerExec ROPGameStatus"면 서버 값.
     */
    UFUNCTION(Exec)
    void ROPGameStatus();

private:
    UFUNCTION()
    void OnRep_InGamePhase(EROPInGamePhase OldPhase);

    UFUNCTION()
    void OnRep_ArrivalCount();

    /* 현재 게임 상태 */
    UPROPERTY(ReplicatedUsing = OnRep_InGamePhase)
    EROPInGamePhase InGamePhase = EROPInGamePhase::None;

    /* 현재 상태가 시작된 서버 시간 */
    UPROPERTY(Replicated)
    double PhaseStartServerTime = 0.0;

    /* 실제 도착한 플레이어 수 */
    UPROPERTY(ReplicatedUsing = OnRep_ArrivalCount)
    int32 NumArrivedPlayers = 0;

    /* 맵 이동 도착할것으로 기대되는 플레이어 수 */
    UPROPERTY(ReplicatedUsing = OnRep_ArrivalCount)
    int32 NumExpectedPlayers = 0;
};
