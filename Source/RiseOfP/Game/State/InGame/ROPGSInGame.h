// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGSInGame.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnInGamePhaseChanged, EROPInGamePhase, NewPhase, EROPInGamePhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnArrivalCountChanged, int32, NumArrived, int32, NumExpected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FROPOnReviveGaugeChanged, int32, NewGauge, int32, OldGauge, int32, MaxGauge);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FROPOnAllDownedCountdownChanged, double, DeadlineServerTime);

class UROPCoopRules;

/**
 * 인게임(원정) GameState. 진행 단계, 입장 대기 인원, 팀 공용 소생 게이지, 이번 판의 협동 규칙을 모든 머신에 복제한다.
 */
UCLASS()
class RISEOFP_API AROPGSInGame : public AROPGameStateBase
{
    GENERATED_BODY()

private:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void BeginPlay() override;

public:
    /* 서버 전용(GameMode가 호출). */
    void SetInGamePhase(EROPInGamePhase NewPhase);
    void SetArrivalCount(int32 NewNumArrived, int32 NewNumExpected);

    /* 서버 전용. 게이지가 비용 이상이면 차감하고 true, 모자라면 차감하지 않고 false. */
    bool TryConsumeReviveGauge(int32 Cost);

    /* 서버 전용(GameMode가 InitGameState에서). 이번 판의 규칙. BeginPlay보다 먼저 정해야 게이지가 그 최대치로 채워진다 */
    void SetCoopRules(const UROPCoopRules* NewRules);

    /* 서버 전용. 전원 기절 카운트다운이 끝나는 서버 시각 (0 = 카운트다운 없음) */
    void SetAllDownedDeadline(double NewDeadlineServerTime);

public:
    UFUNCTION(BlueprintPure, Category = "InGame")
    EROPInGamePhase GetInGamePhase() const { return InGamePhase; }

    /* 현재 단계가 시작된 서버 월드 시각(초). 로딩 화면의 남은 대기 시간 표시 등에 사용. */
    UFUNCTION(BlueprintPure, Category = "InGame")
    double GetPhaseStartServerTime() const { return PhaseStartServerTime; }

    UFUNCTION(BlueprintPure, Category = "InGame")
    int32 GetNumArrivedPlayers() const { return NumArrivedPlayers; }

    UFUNCTION(BlueprintPure, Category = "InGame")
    int32 GetNumExpectedPlayers() const { return NumExpectedPlayers; }

    UFUNCTION(BlueprintPure, Category = "InGame|Revive")
    int32 GetReviveGauge() const { return ReviveGauge; }

    UFUNCTION(BlueprintPure, Category = "InGame|Revive")
    int32 GetMaxReviveGauge() const;

    /* 비용을 낼 수 있는지 (모든 머신, 클라이언트는 복제된 값 기준). 비용 0 이하는 항상 참. */
    UFUNCTION(BlueprintPure, Category = "InGame|Revive")
    bool CanAffordRevive(int32 Cost) const;

    /* 소생할 수 있는 단계인지 (탐험·보스전). 전멸 연출 중에는 일어나지 못하게 막는다 */
    UFUNCTION(BlueprintPure, Category = "InGame|Revive")
    bool IsRevivePhase() const;

    /**
     * 이번 판의 협동 규칙 (모든 머신). 값을 읽는 입구는 이것 하나.
     * 서버가 고른 규칙이 아직 복제되지 않았으면 프로젝트 설정의 기본 규칙을 돌려주므로 null이 아니다.
     */
    UFUNCTION(BlueprintPure, Category = "InGame|Coop")
    const UROPCoopRules* GetCoopRules() const;

    /* 전원 기절 카운트다운이 끝나는 서버 시각 (0 = 카운트다운 없음). 남은 시간 = 이 값 - GetServerWorldTimeSeconds() */
    UFUNCTION(BlueprintPure, Category = "InGame|Wipe")
    double GetAllDownedDeadlineServerTime() const { return AllDownedDeadlineServerTime; }

public:
    /* 서버·모든 클라이언트에서 호출. */
    UPROPERTY(BlueprintAssignable, Category = "InGame")
    FROPOnInGamePhaseChanged OnInGamePhaseChanged;

    UPROPERTY(BlueprintAssignable, Category = "InGame")
    FROPOnArrivalCountChanged OnArrivalCountChanged;

    UPROPERTY(BlueprintAssignable, Category = "InGame|Revive")
    FROPOnReviveGaugeChanged OnReviveGaugeChanged;

    /* 전원 기절 카운트다운 시작·해제 (Deadline 0 = 해제) */
    UPROPERTY(BlueprintAssignable, Category = "InGame|Wipe")
    FROPOnAllDownedCountdownChanged OnAllDownedCountdownChanged;

public:
    /*
     * 시험용 콘솔 명령 (개발 빌드 전용). 입력한 머신이 가진 값을 출력한다.
     * 클라이언트에서 그냥 입력하면 복제된 값, "ServerExec ROPGameStatus"면 서버 값.
     */
    UFUNCTION(Exec)
    void ROPGameStatus();

private:
    UFUNCTION()
    void OnRep_ReviveGauge(int32 OldGauge);

    /* 서버 전용. 값을 바꾸고 서버 쪽에도 알린다. */
    void SetReviveGauge(int32 NewGauge);

    UFUNCTION()
    void OnRep_InGamePhase(EROPInGamePhase OldPhase);

    UFUNCTION()
    void OnRep_ArrivalCount();

    UFUNCTION()
    void OnRep_AllDownedDeadline();

private:
    /* 이번 판의 협동 규칙 (서버가 골라 복제. 에셋이라 경로로 식별되어 클라이언트도 같은 에셋을 본다) */
    UPROPERTY(Replicated)
    TObjectPtr<UROPCoopRules> CoopRules;

    /* 전원 기절 카운트다운이 끝나는 서버 시각 (0 = 없음) */
    UPROPERTY(ReplicatedUsing = OnRep_AllDownedDeadline)
    double AllDownedDeadlineServerTime = 0.0;

    /* 팀 공용 소생 게이지 현재 값 */
    UPROPERTY(ReplicatedUsing = OnRep_ReviveGauge)
    int32 ReviveGauge = 0;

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
