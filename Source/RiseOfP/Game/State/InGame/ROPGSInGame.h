// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include <Game/Defines/ROPGameStructs.h>
#include "ROPGSInGame.generated.h"

class AROPMonsterBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnInGamePhaseChanged, EROPInGamePhase, NewPhase, EROPInGamePhase, OldPhase);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnArrivalCountChanged, int32, NumArrived, int32, NumExpected);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FROPOnReviveGaugeChanged, int32, NewGauge, int32, OldGauge, int32, MaxGauge);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FROPOnAllDownedCountdownChanged, double, DeadlineServerTime);
/* 보스방 입장 내용이 바뀌었을 때 (시작·끝. 서버와 모든 클라이언트) */
DECLARE_MULTICAST_DELEGATE(FROPOnBossEntryChanged);
/* 현재 보스가 바뀌었다 (스폰·제거·페이즈 교체. 없으면 nullptr) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnCurrentBossChanged, AROPMonsterBase* /*NewBoss*/);
/* 보스 페이즈 전환 암전이 켜지거나 꺼졌다 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnBossPhaseBlackoutChanged, bool /*bBlackout*/);

/* 보스 대사가 시작됨 (행 이름 = 보스 대사 표의 대사 묶음, 줄 번호) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnBossMonologue, FName /*RowName*/, int32 /*LineIndex*/);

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

    /* 서버 전용(GameMode가 호출). 보스방 입장 시작 / 끝 */
    void SetBossEntry(const FROPBossEntry& NewEntry);
    void ClearBossEntry();

    /* 서버 전용(GameMode가 호출). 진행 중인 보스방 입장의 단계를 넘긴다 (뒤로 가지 않는다) */
    void SetBossEntryStage(EROPBossEntryStage NewStage);

    /* 서버 전용(보스 관리 컴포넌트가 호출). 지금 보스 (없으면 nullptr) */
    void SetCurrentBoss(AROPMonsterBase* NewBoss);

    /* 서버 전용(보스 관리 컴포넌트가 호출). 보스 페이즈 전환 암전을 켜고 끈다 (모든 플레이어의 화면이 검게 가려진다) */
    void SetBossPhaseBlackout(bool bNewBlackout);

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

    /* 진행 중인 보스방 입장 (IsValid가 거짓이면 입장 중이 아니다) */
    const FROPBossEntry& GetBossEntry() const { return BossEntry; }

    /* 지금 보스 (없으면 nullptr). 스폰된 직후 등장 대기 중인 보스도 포함한다.
       클라이언트는 보스 액터가 아직 복제되지 않았으면 nullptr이고, 도착하면 OnCurrentBossChanged가 다시 불린다 */
    UFUNCTION(BlueprintPure, Category = "InGame|Boss")
    AROPMonsterBase* GetCurrentBoss() const { return CurrentBoss; }

    /* 보스와 싸우는 중인지 : 보스가 있고, 보스방 입장이 안쪽 도착 이후이거나 보스전 단계.
       보스 체력바를 보이는 조건이자 보스 음악을 트는 조건 (HUD와 BGM 서브시스템이 같은 기준을 쓴다) */
    bool IsBossEngaged() const;

    /* 보스 페이즈 전환 암전 중인지 */
    bool IsBossPhaseBlackout() const { return bBossPhaseBlackout; }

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

    /* 보스방 입장 시작·끝 (서버와 모든 클라이언트) */
    FROPOnBossEntryChanged OnBossEntryChanged;

    /* 현재 보스가 바뀌었다 (서버와 모든 클라이언트). 보스 체력바 등이 구독한다 */
    FROPOnCurrentBossChanged OnCurrentBossChanged;

    /* 보스 페이즈 전환 암전이 켜지거나 꺼졌다 (서버와 모든 클라이언트). HUD가 구독해 화면을 가린다 */
    FROPOnBossPhaseBlackoutChanged OnBossPhaseBlackoutChanged;

    /* 보스 대사가 시작됨 (각 클라이언트. UROPSoundSubsystem이 구독해 음성·자막을 낸다) */
    FROPOnBossMonologue OnBossMonologue;

    /**
     * 보스 대사를 모든 클라이언트에 알린다 (서버가 부른다 : UROPBossEncounterComponent가 줄을 고른 뒤).
     * 값이 아니라 한 번 일어나는 일이라 복제 변수 대신 멀티캐스트로 보낸다. 문구·음성이 아니라 표의 (행 이름, 줄 번호)만 간다.
     * 대사 도중에 접속한 클라이언트는 그 대사를 받지 못한다.
     */
    UFUNCTION(NetMulticast, Reliable)
    void MulticastBossMonologue(FName RowName, uint8 LineIndex);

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

    UFUNCTION()
    void OnRep_BossEntry();

    UFUNCTION()
    void OnRep_CurrentBoss();

    UFUNCTION()
    void OnRep_BossPhaseBlackout();

private:
    /* 이번 판의 협동 규칙 (서버가 골라 복제. 에셋이라 경로로 식별되어 클라이언트도 같은 에셋을 본다) */
    UPROPERTY(Replicated)
    TObjectPtr<UROPCoopRules> CoopRules;

    /* 전원 기절 카운트다운이 끝나는 서버 시각 (0 = 없음) */
    UPROPERTY(ReplicatedUsing = OnRep_AllDownedDeadline)
    double AllDownedDeadlineServerTime = 0.0;

    /* 진행 중인 보스방 입장 (Gate가 비어 있으면 입장 중이 아님) */
    UPROPERTY(ReplicatedUsing = OnRep_BossEntry)
    FROPBossEntry BossEntry;

    /* 지금 보스 (없으면 nullptr) */
    UPROPERTY(ReplicatedUsing = OnRep_CurrentBoss)
    TObjectPtr<AROPMonsterBase> CurrentBoss;

    /* 보스 페이즈 전환 암전 중인지 (죽은 보스를 다음 페이즈 보스로 바꾸는 동안 화면을 가린다) */
    UPROPERTY(ReplicatedUsing = OnRep_BossPhaseBlackout)
    bool bBossPhaseBlackout = false;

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
