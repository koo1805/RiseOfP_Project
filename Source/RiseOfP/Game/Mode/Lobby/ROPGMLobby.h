// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/Mode/ROPGameModeBase.h>
#include "ROPGMLobby.generated.h"

class AROPGSLobby;
class AROPStargazer;
struct FROPTravelDestinationId;

/**
 * 호텔 로비 GameMode. 플레이어를 모으고 인게임 맵으로 seamless 이동시킨다.
 *
 * 출발 규칙 (단계와 내용은 AROPGSLobby가 복제한다)
 *  1. 누구나 별바라기에서 지역을 확정하면 출발 준비가 시작된다 (RequestDeparture → Assembling). 이미 준비 중이면 거절
 *  2. 접속한 전원이 그 별바라기의 고리(AROPStargazer::DepartureRingRadius) 안에 들어오면 카운트다운 (AllReady, DepartureCountdownTime초)
 *     - 카운트다운 중 누가 고리 밖으로 나가면 취소하고 Assembling으로 돌아간다 (다시 다 모이면 처음부터 센다)
 *     - 카운트다운 중 누가 접속을 끊어도 남은 전원이 고리 안이면 계속 센다
 *     - 카운트다운 중에는 새 접속을 받지 않는다
 *  3. 카운트다운이 끝나면 전원이 앉으며 사라지는 연출을 하고(Departing, DepartureMotionTime초) 그 지역의 맵으로 이동한다 (Traveling)
 *     - 연출이 시작되면 취소할 수 없고 고리 안 인원도 더 보지 않는다
 *  4. 출발을 시작한 플레이어만 취소할 수 있다 (별바라기를 다시 사용 → CancelDeparture). 그 플레이어가 접속을 끊어도 취소된다
 *     - 시작한 플레이어가 고리 밖으로 나가는 것만으로는 취소되지 않는다
 *  최소 인원·시간 제한은 없다 (혼자여도 고리 안에 서면 출발한다).
 */
UCLASS()
class RISEOFP_API AROPGMLobby : public AROPGameModeBase
{
    GENERATED_BODY()

public:
    AROPGMLobby();

private:
    virtual void InitGameState() override;
    virtual void Logout(AController* Exiting) override;

public:
    /* 새 접속을 받는 중인지(GameSession이 확인). */
    virtual bool IsAcceptingNewPlayers() const override;

    /* 서버 전용: 고리에 모이는 과정 없이 기본 인게임 맵(ExpeditionMap)으로 출발 (시험용 콘솔 명령이 쓴다). 이미 출발 중이면 false. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Lobby")
    bool StartExpedition();

private:
    AROPGSLobby* GetLobbyGameState() const;

#pragma region [Departure]
public:
    /**
     * 서버 전용: 출발 준비를 시작한다 (Requester가 Stargazer에서 DestinationId 지역을 확정했다).
     * 이미 출발 준비·이동 중이거나, 그 별바라기의 지역 목록에 없는 지역이거나, 지역에 맵이 없으면 false.
     */
    bool RequestDeparture(AController* Requester, AROPStargazer* Stargazer, const FROPTravelDestinationId& DestinationId);

    /* 서버 전용: 출발 준비를 취소한다. 출발을 시작한 플레이어가 아니거나 출발 준비 중이 아니면 false */
    bool CancelDeparture(AController* Requester);

private:
    /* 출발 준비 중 주기적으로 : 전원이 고리 안인지 보고 카운트다운을 시작·취소하고, 시각이 되면 이동한다 */
    void UpdateDeparture();

    /* 출발 별바라기의 고리 안에 캐릭터가 있는 인원(OutGatheredCount)과 세는 대상인 접속 인원(OutPlayerCount)을 센다 */
    void CountPlayersInDepartureRing(int32& OutGatheredCount, int32& OutPlayerCount) const;

    /* 출발 준비를 접고 Gathering으로 돌아간다 */
    void StopDeparture();

    /* 떠나는 연출을 시작하고 DepartureMotionTime 뒤에 Map으로 이동한다 (단계 Departing). 맵이 없으면 false */
    bool BeginDepartureMotion(const TSoftObjectPtr<UWorld>& Map);

    /* 떠나는 연출이 끝남 → 이동 */
    void HandleDepartureMotionFinished();

    /* Map으로 이동을 시작한다 (단계 Traveling). 실패하면 false, 단계는 건드리지 않는다 */
    bool TravelToMap(const TSoftObjectPtr<UWorld>& Map);
#pragma endregion

#pragma region [Test Commands]
    /*
     * 시험용 콘솔 명령 (개발 빌드 전용). GameMode는 서버에만 있으므로 클라이언트에서는 "ServerExec ROPStartExpedition"으로 입력한다.
     */
public:
    /* 인게임 맵으로 출발 */
    UFUNCTION(Exec)
    void ROPStartExpedition();
#pragma endregion

private:
    FTimerHandle DepartureTimerHandle;
    FTimerHandle DepartureMotionTimerHandle;

    /* 떠나는 연출이 끝나면 이동할 맵 */
    TSoftObjectPtr<UWorld> PendingTravelMap;

private:
    /* 기본 인게임 맵 (StartExpedition·시험용 콘솔 명령이 쓴다. 별바라기 출발은 고른 지역의 맵으로 간다) */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    TSoftObjectPtr<UWorld> ExpeditionMap;

    /* 전원이 고리 안에 모인 뒤 출발까지의 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Departure", meta = (ClampMin = "0.0"))
    float DepartureCountdownTime = 5.f;

    /* 출발 준비 중 고리 안 인원을 확인하는 간격(초) */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby|Departure", meta = (ClampMin = "0.02"))
    float DepartureCheckInterval = 0.1f;
};
