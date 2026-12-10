// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/Mode/ROPGameModeBase.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGMInGame.generated.h"

class AROPGSInGame;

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
 */
UCLASS()
class RISEOFP_API AROPGMInGame : public AROPGameModeBase
{
    GENERATED_BODY()

public:
    AROPGMInGame();

    /* 새 접속을 받는지(GameSession이 확인). 받지 않는다(seamless 이동으로만 입장). PIE로 바로 켠 시험만 입장 대기 동안 예외. */
    bool IsAcceptingNewPlayers() const;

    /* 서버 전용: 진행 단계 변경(보스전 진입·클리어 등). */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "InGame")
    void SetInGamePhase(EROPInGamePhase NewPhase);

    UFUNCTION(BlueprintPure, Category = "InGame")
    EROPInGamePhase GetInGamePhase() const;

    /* 서버 전용: 호텔 로비로 seamless 복귀(전멸 등). */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "InGame")
    bool ReturnToHotel(EROPInGamePhase ReasonPhase = EROPInGamePhase::Wiped);

protected:
    virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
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
