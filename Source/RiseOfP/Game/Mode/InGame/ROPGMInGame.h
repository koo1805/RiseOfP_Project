// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/Mode/ROPGameModeBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGMInGame.generated.h"

class AROPGSInGame;
class AROPPlayerState;
class APlayerState;
class UROPCoopRules;
class AROPBossGate;
class AROPEnemySpawner;
class UROPBossEncounterComponent;
class AController;
enum class EROPPlayerLifeState : uint8;

/**
 * 인게임(원정) GameMode.
 * WaitingPlayers 동안 캐릭터 스폰을 보류하고, 기대 인원이 모두 들어오면 한꺼번에 스폰한 뒤 Exploring으로 넘어간다.
 * ArrivalTimeout 안에 맵 로드를 끝내지 못한 인원은 추방하고 나머지로 시작한다. 도착 인원이 0명이면 원정 실패(Aborted)로 호텔에 돌아간다.
 *
 * 기대 인원:
 *  - URL 옵션 ?ExpectedPlayers=N 이 있으면 그 값
 *  - seamless 이동으로 들어왔으면 넘어온 플레이어 컨트롤러 수
 *  - PIE로 바로 켰으면 PIE 클라이언트 수
 *  - 그 밖은 GameSession 최대 인원
 *
 * 전멸 (탐험·보스전 중, 서버) :
 *  - 접속 중인 전원이 기절·사망이고 공용 소생 게이지가 셀프 소생 비용보다 적으면 바로 전멸
 *  - 전원이 쓰러졌지만 게이지가 남아 있으면 협동 규칙 AllDownedWipeTime 동안 기다리고, 아무도 일어나지 않으면 전멸
 *  - 전멸 → Wiped 단계(클라이언트 사망 화면 연출, 소생 막힘) → WipeReturnDelay 뒤 호텔로 이동
 *  - 생존 상태 변경·플레이어 추가·제거·퇴장 때마다 다시 검사한다 (게이지는 소생으로만 줄어 생존 상태 변경으로 충분)
 *
 * 클리어 (보스 처치, 서버) :
 *  - NotifyBossDefeated → Cleared 단계(여유 구간 ClearCelebrateTime. 쓰러진 플레이어를 모두 일으킨다, 게이지 차감 없음)
 *    → Returning 단계(귀환 카운트다운 ClearReturnDelay) → 떠나는 연출 → 호텔로 이동
 *  - 클리어 중에 다시 쓰러진 플레이어도 바로 일으킨다
 *
 * 전원 퇴장 (서버) :
 *  - 입장 대기가 끝난 뒤 마지막 플레이어가 나가면 Aborted 단계로 바꾸고 바로 호텔로 이동 (빈 서버가 다시 로비에서 광고되게)
 *  - 입장 대기 중 전원 퇴장은 기존대로 도착 제한 시간이 끝날 때 Aborted
 */
UCLASS()
class RISEOFP_API AROPGMInGame : public AROPGameModeBase
{
    GENERATED_BODY()

public:
    AROPGMInGame();

    /* 새 접속을 받는지(GameSession이 확인). 받지 않는다(seamless 이동으로만 입장). PIE로 바로 켠 시험만 입장 대기 동안 예외. */
    virtual bool IsAcceptingNewPlayers() const override;

    /* 서버 전용: 진행 단계 변경(보스전 진입·클리어 등). */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "InGame")
    void SetInGamePhase(EROPInGamePhase NewPhase);

    UFUNCTION(BlueprintPure, Category = "InGame")
    EROPInGamePhase GetInGamePhase() const;

    /* 서버 전용: 호텔 로비로 seamless 복귀(전멸 등). */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "InGame")
    bool ReturnToHotel(EROPInGamePhase ReasonPhase = EROPInGamePhase::Wiped);

    /* 서버 전용: 보스를 잡았다 → 클리어 (탐험·보스전일 때만). 쓰러진 플레이어를 일으키고 ClearReturnDelay 뒤 호텔로 */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "InGame")
    void NotifyBossDefeated();

#pragma region [Test Commands]
    /*
     * 시험용 콘솔 명령 (개발 빌드 전용). GameMode는 서버에만 있으므로 클라이언트에서는 "ServerExec ROPForceStart"처럼 입력한다.
     */
public:
    /* 입장 대기를 건너뛰고 지금 도착한 인원으로 원정 시작 (WaitingPlayers일 때만) */
    UFUNCTION(Exec)
    void ROPForceStart();

    /* 진행 단계만 바꾼다 (이동 없음). 예 : ROPSetPhase BossFight */
    UFUNCTION(Exec)
    void ROPSetPhase(const FString& PhaseName);

    /* 호텔로 복귀. 이유 단계 Wiped(기본) / Returning / Aborted */
    UFUNCTION(Exec)
    void ROPReturnToHotel(const FString& ReasonPhaseName = TEXT("Wiped"));

    /* 지금 바로 전멸 처리 (사망 화면 연출 → 복귀 대기 → 호텔). 탐험·보스전일 때만 */
    UFUNCTION(Exec)
    void ROPForceWipe();

    /* 지금 바로 보스를 잡은 것처럼 클리어 처리 (자동 부활 → 귀환 카운트다운 → 호텔). 탐험·보스전일 때만 */
    UFUNCTION(Exec)
    void ROPForceClear();

    /* 진행 중인 보스방 입장을 취소한다 (시험용. 입장 동작 중인 플레이어는 그대로 동작을 마친다) */
    UFUNCTION(Exec)
    void ROPEndBossEntry();

    /* 접속한 모든 플레이어를 보스방 입구(막 바깥) 앞에 나란히 세운다. 쓰러진 플레이어도 그대로 옮긴다. Shipping 서버 창에서도 쓸 수 있다 */
    UFUNCTION(Exec)
    void ROPGoToBossGate();

private:
    /* 짧은 이름(BossFight)으로 단계를 찾는다. 없으면 false */
    static bool ParseInGamePhase(const FString& PhaseName, EROPInGamePhase& OutPhase);
#pragma endregion

protected:
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
    virtual void InitGameState() override;
    virtual void StartPlay() override;
    virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
    virtual void Logout(AController* Exiting) override;

private:
    AROPGSInGame* GetInGameGameState() const;

    /* 첫 입장 또는 StartPlay 중 먼저 오는 쪽에서 한 번: WaitingPlayers 진입, 기대 인원 결정, 타이머 시작 */
    void BeginWaitingPlayers();
    int32 ResolveExpectedPlayerCount() const;

    void UpdateArrivalCount();
    void TryStartExpedition();
    void OnArrivalTimeout();
    void StartExpedition();
    /* 입장 대기 후 도착한 플레이어의 캐릭터 스폰 */
    void SpawnArrivedPlayer(APlayerController* PC);

    /* 실제 호텔 이동 (단계는 바꾸지 않는다) */
    bool TravelToHotel();

    /* 입장 대기가 끝난 뒤 접속자가 0명이 되면 원정을 끝내고 호텔로 (Aborted). 이미 복귀 중이면 그대로 */
    void HandleAllPlayersLeft();

    /* 월드에 남은 플레이어 컨트롤러 수 (Excluding 제외, seamless 교체 중인 것 제외) */
    int32 CountRemainingPlayers(const AController* Excluding) const;

    /* 월드가 내려가는 중인지 (PIE 중지, 서버 종료). 이때 생기는 접속 종료·맵 이동은 무시한다 */
    bool IsWorldTearingDown() const;

#pragma region [Coop Rules]
private:
    /* 이번 판의 협동 규칙을 고른다. 지금은 프로젝트 설정의 기본 규칙 (난이도가 생기면 Options로 고른다) */
    const UROPCoopRules* SelectCoopRules() const;
#pragma endregion

#pragma region [Wipe]
private:
    /* GameState의 플레이어 추가·제거를 구독 (InitGameState에서 한 번) */
    void BindWipeWatch();

    /* 플레이어 생존 상태 구독 (중복 구독 안 함) */
    void WatchPlayerLifeState(APlayerState* PlayerState);

    void OnWatchedPlayerStateAdded(APlayerState* PlayerState);
    void OnWatchedPlayerStateRemoved(APlayerState* PlayerState);
    void OnWatchedPlayerLifeStateChanged(AROPPlayerState* PlayerState, EROPPlayerLifeState NewState, EROPPlayerLifeState OldState);

    /* 전멸 조건을 다시 검사한다 (카운트다운 시작·해제, 즉시 전멸) */
    void EvaluateWipe();

    /* 다음 틱에 다시 검사 (퇴장 처리처럼 PlayerState 정리가 끝난 뒤에 봐야 할 때) */
    void EvaluateWipeNextTick();

    /* 전원 기절 카운트다운 해제 */
    void ClearAllDownedCountdown();

    void OnAllDownedTimeout();

    /* 전멸 : Wiped 단계로 바꾸고 복귀 대기 뒤 호텔로 */
    void BeginWipe();

    void OnWipeReturnTimer();

private:
    FTimerHandle AllDownedTimerHandle;
    FTimerHandle WipeReturnTimerHandle;
#pragma endregion

#pragma region [Boss Entry]
    /*
     * 보스방 입장 (탐험 중, 서버)
     *  - 플레이어가 막에 상호작용하면 막(AROPBossGate)이 OnInteracted를 낸다. GameMode는 시작할 때 월드의 막을 찾아 구독해 둔다
     *  - 받으면 입장할 수 있는지 다시 확인(AROPBossGate::CheckEntry : 탐험 단계, 진행 중인 입장 없음, 접속한 전원이 쓰러지지 않고 모임 범위 안)
     *  - 통과하면 GameState에 입장 내용(막, 누른 플레이어, 단계 Approaching)을 넣고 전원에게 입장 동작 이벤트를 보낸다
     *    (누른 플레이어 = Event.Character.BossEntry.Walk → UROPGA_BossEntryWalk, 나머지 = .Follow → UROPGA_BossEntryFollow)
     *  - 통과 Ability가 몽타주 노티파이를 받아 막에 알리면(OnEntryStageReached) 단계를 넘긴다 → 복제 → 각 머신의 막이 WallOpen 동안 열린다
     *  - 각자의 입장 동작이 끝날 때마다(OnEntryFinished) 참가자에서 뺀다. 전원이 끝나면 입장을 끝내고 보스전(BossFight)으로 바꾼다
     *  - 통과가 끊기거나 누른 플레이어가 접속을 끊으면 취소한다 (탐험 그대로)
     */
public:
    /* 서버 전용: 진행 중인 보스방 입장을 끝낸다. 취소가 아니면 보스전 단계로 바꾼다 (bCancelled = 끝까지 가지 못하고 취소 → 탐험 그대로) */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "InGame|BossEntry")
    void EndBossEntry(bool bCancelled);

private:
    /* 월드의 막을 찾아 상호작용 이벤트를 구독한다 (StartPlay에서 한 번) */
    void BindBossGates();

    /* 플레이어가 막에 상호작용했다 → 조건을 확인하고 입장을 시작한다 */
    void HandleBossGateInteracted(AROPBossGate* Gate, AController* Interactor);

    /* 입장이 어느 단계에 닿았다 → GameState의 단계를 넘긴다 */
    void HandleBossGateEntryStageReached(AROPBossGate* Gate, EROPBossEntryStage Stage);

    /* 플레이어 한 명의 입장 동작이 끝났다 → 참가자에서 빼고, 전원이 끝났으면 입장을 끝낸다 */
    void HandleBossGateEntryFinished(AROPBossGate* Gate, AActor* Participant, bool bCancelled);

    /* 남은 참가자가 없으면 입장을 끝낸다 (→ 보스전) */
    void TryFinishBossEntry();

private:
    /* 입장 동작이 아직 끝나지 않은 플레이어 */
    TArray<TWeakObjectPtr<APlayerState>> BossEntryParticipants;
#pragma endregion

#pragma region [Boss Encounter]
    /*
     * 보스 스폰·깨우기·제거 (서버). 실제 일은 보스 관리 컴포넌트가 하고, GameMode는 언제 부를지만 정한다
     *  - 보스방 입장이 시작되면 SpawnBoss (플레이어가 막을 통과하는 동안 보스는 등장 동작의 대기 구간에서 기다린다)
     *  - 통과자가 안쪽에 도착하면(WalkerInside) EngageBoss : 접속한 전원을 보스가 쫓을 대상으로 알려 준다 (보스가 깨어나 등장 동작을 한다)
     *  - 입장이 취소되면 DespawnBoss
     *  - 보스가 죽으면 컴포넌트가 다음 페이즈를 스폰하고, 마지막 페이즈까지 죽으면 OnAllBossesDefeated → NotifyBossDefeated(클리어)
     */
public:
    UROPBossEncounterComponent* GetBossEncounterComponent() const { return BossEncounterComponent; }

private:
    /*
     * 보스 페이즈 전환 중 플레이어 다시 세우기 (서버)
     *  - 컴포넌트가 보스를 바꾸는 순간(화면이 검다) : 접속한 전원에게 입장에 쓴 막의 안쪽 자리(AROPBossGate::GetResetPoints)를
     *    하나씩 배정해 이벤트(Event.Character.BossPhaseReset, OptionalObject = 자리 컴포넌트)를 보낸다
     *  - 실제로 옮기고 행동·이동을 막았다 푸는 것은 각 플레이어의 UROPGA_BossPhaseReset이 한다
     */
    void HandleBossPhaseSwapping();


private:
    UPROPERTY(VisibleAnywhere, Category = "Components")
    TObjectPtr<UROPBossEncounterComponent> BossEncounterComponent;

    /* 이번 보스전에 들어올 때 쓴 막 (입장이 끝난 뒤에도 기억한다. 페이즈 전환 때 플레이어를 다시 세울 자리를 여기서 얻는다) */
    TWeakObjectPtr<AROPBossGate> BossFightGate;
#pragma endregion

#pragma region [Spawner Reward]
    /*
     * 몬스터 스포너 전멸 보상 (서버)
     *  - 시작할 때 월드의 스포너를 찾아 구독해 두고, 전멸 이벤트를 받으면 스포너가 들고 있는 소모품을 접속한 전원에게 충전해 준다
     *  - 획득 알림은 띄우지 않는다. 수량이 늘어난 플레이어에게만 충전 연출(GameplayCue.Item.Recharge)을 실행한다
     *  - 탐험·보스전이 아니면(전멸, 귀환 중) 주지 않는다
     */
private:
    /* 월드의 스포너를 찾아 전멸 이벤트를 구독한다 (StartPlay에서 한 번) */
    void BindEnemySpawners();

    void HandleSpawnerEnemiesDead(AROPEnemySpawner* Spawner);

    /* 접속 중인 모든 플레이어에게 같은 소모품을 각각 충전해 준다 (최대 수량까지, 기절·사망한 플레이어 포함) */
    void RechargeAllPlayers(const TArray<FROPDropItem>& Items);
#pragma endregion

#pragma region [Clear]
private:
    /* 클리어 : Cleared 단계로 바꾸고, 쓰러진 플레이어를 일으키고, 여유 시간(ClearCelebrateTime) 뒤 귀환 카운트다운으로 */
    void BeginClear();

    /* 여유 시간이 끝났다 → Returning 단계로 바꾸고 ClearReturnDelay 뒤 호텔로 */
    void BeginClearReturn();

    /* 쓰러진(기절) 플레이어를 모두 일으킨다 (소생 이벤트를 직접 보내 게이지를 쓰지 않는다) */
    void ReviveAllDownedPlayers();

    /* 기절한 플레이어 한 명을 일으킨다 */
    void RevivePlayer(AROPPlayerState* PlayerState);

    /* 귀환 카운트다운이 끝났다 → 전원이 떠나는 연출을 하고 DepartureMotionTime 뒤 호텔로 */
    void OnClearReturnTimer();

    void OnClearDepartureFinished();

private:
    /* 클리어 직후 여유 시간 타이머 (Cleared 단계) */
    FTimerHandle ClearCelebrateTimerHandle;

    /* 귀환 카운트다운, 이어서 떠나는 연출이 끝나기를 기다리는 타이머 (Returning 단계) */
    FTimerHandle ClearReturnTimerHandle;
#pragma endregion

    /* 이 시간 안에 맵 로드를 끝내지 못한 인원은 추방(초) */
    UPROPERTY(EditDefaultsOnly, Category = "InGame|Waiting", meta = (ClampMin = "1.0"))
    float ArrivalTimeout = 60.0f;

    /* 돌아갈 호텔 맵 */
    UPROPERTY(EditDefaultsOnly, Category = "InGame")
    TSoftObjectPtr<UWorld> HotelMap;

    /* 맵 로드를 끝내고 스폰을 기다리는 플레이어 */
    TArray<TWeakObjectPtr<APlayerController>> ArrivedPlayers;

    int32 ExpectedPlayerCount = 0;
    int32 OptionExpectedPlayers = 0;

    FTimerHandle ArrivalTimeoutHandle;
};
