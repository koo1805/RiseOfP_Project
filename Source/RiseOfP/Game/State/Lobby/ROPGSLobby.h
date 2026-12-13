// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include <Game/Defines/ROPGameStructs.h>
#include "ROPGSLobby.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnLobbyPhaseChanged, EROPLobbyPhase, NewPhase, EROPLobbyPhase, OldPhase);

/* 출발 준비 내용이 바뀌었을 때 (시작·취소) */
DECLARE_MULTICAST_DELEGATE(FROPOnLobbyDepartureChanged);

/* 출발 고리 안에 모인 인원 / 접속한 인원이 바뀌었을 때 */
DECLARE_MULTICAST_DELEGATE(FROPOnLobbyDepartureHeadcountChanged);

/**
 * 호텔 로비 GameState. 로비 진행 단계와 출발 준비 내용을 모든 머신에 복제한다.
 *
 * 출발 흐름 (규칙은 서버의 AROPGMLobby가 정한다)
 *  Gathering → (누군가 별바라기에서 지역을 확정) → Assembling : Departure가 채워진다
 *  Assembling → (접속한 전원이 별바라기 고리 안) → AllReady : DepartureDeadlineServerTime에 출발
 *  AllReady → (누가 고리 밖으로) → Assembling,  (시각이 됨) → Traveling
 *  Assembling / AllReady → (시작한 플레이어가 취소하거나 접속을 끊음) → Gathering : Departure가 비워진다
 */
UCLASS()
class RISEOFP_API AROPGSLobby : public AROPGameStateBase
{
    GENERATED_BODY()

private:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

public:
    /* 서버 전용(GameMode가 호출). */
    void SetLobbyPhase(EROPLobbyPhase NewPhase);

    /* 서버 전용(GameMode가 호출). 출발 준비 내용을 넣거나 비운다 */
    void SetDeparture(const FROPLobbyDeparture& NewDeparture);
    void ClearDeparture();

    /* 서버 전용(GameMode가 호출). 출발 카운트다운이 끝나는 서버 월드 시각 (0 = 카운트다운 없음) */
    void SetDepartureDeadlineServerTime(double NewDeadline);

    /* 서버 전용(GameMode가 호출). 출발 고리 안에 모인 인원과 접속한 인원 (출발 준비 중이 아니면 0, 0) */
    void SetDepartureHeadcount(int32 NewGatheredCount, int32 NewPlayerCount);

public:
    UFUNCTION(BlueprintPure, Category = "Lobby")
    EROPLobbyPhase GetLobbyPhase() const { return LobbyPhase; }

    /* 현재 단계가 시작된 서버 월드 시각(초). */
    UFUNCTION(BlueprintPure, Category = "Lobby")
    double GetPhaseStartServerTime() const { return PhaseStartServerTime; }

    /* 출발 카운트다운이 끝나는 서버 월드 시각 (0 = 카운트다운 없음) */
    UFUNCTION(BlueprintPure, Category = "Lobby")
    double GetDepartureDeadlineServerTime() const { return DepartureDeadlineServerTime; }

public:
    /* 출발 준비 내용. IsValid()가 false면 출발 준비 중이 아니다 */
    const FROPLobbyDeparture& GetDeparture() const { return Departure; }

    /* 출발 고리 안에 모인 인원 / 세는 대상인 접속 인원 (서버가 주기적으로 세서 복제한다) */
    int32 GetDepartureGatheredCount() const { return DepartureGatheredCount; }
    int32 GetDeparturePlayerCount() const { return DeparturePlayerCount; }

public:
    /* 서버·모든 클라이언트에서 호출. */
    UPROPERTY(BlueprintAssignable, Category = "Lobby")
    FROPOnLobbyPhaseChanged OnLobbyPhaseChanged;

    /* 서버·모든 클라이언트에서 호출 (출발 준비 시작·취소) */
    FROPOnLobbyDepartureChanged OnDepartureChanged;

    /* 서버·모든 클라이언트에서 호출 (모인 인원 또는 접속 인원이 바뀜) */
    FROPOnLobbyDepartureHeadcountChanged OnDepartureHeadcountChanged;

public:
    /*
     * 시험용 콘솔 명령 (개발 빌드 전용). 입력한 머신이 가진 값을 출력한다.
     * 클라이언트에서 그냥 입력하면 복제된 값, "ServerExec ROPGameStatus"면 서버 값.
     */
    UFUNCTION(Exec)
    void ROPGameStatus();

private:
    UFUNCTION()
    void OnRep_LobbyPhase(EROPLobbyPhase OldPhase);

    UFUNCTION()
    void OnRep_Departure();

    UFUNCTION()
    void OnRep_DepartureHeadcount();

private:
    UPROPERTY(ReplicatedUsing = OnRep_LobbyPhase)
    EROPLobbyPhase LobbyPhase = EROPLobbyPhase::None;

    UPROPERTY(Replicated)
    double PhaseStartServerTime = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_Departure)
    FROPLobbyDeparture Departure;

    UPROPERTY(Replicated)
    double DepartureDeadlineServerTime = 0.0;

    UPROPERTY(ReplicatedUsing = OnRep_DepartureHeadcount)
    uint8 DepartureGatheredCount = 0;

    UPROPERTY(ReplicatedUsing = OnRep_DepartureHeadcount)
    uint8 DeparturePlayerCount = 0;
};
