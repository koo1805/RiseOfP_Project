// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Game/Mode/ROPGameModeBase.h>
#include "ROPGMLobby.generated.h"

class AROPGSLobby;

/**
 * 호텔 로비 GameMode. 플레이어를 모으고 인게임 맵으로 seamless 이동시킨다.
 */
UCLASS()
class RISEOFP_API AROPGMLobby : public AROPGameModeBase
{
    GENERATED_BODY()

public:
    AROPGMLobby();

    /* 새 접속을 받는 중인지(GameSession이 확인). */
    bool IsAcceptingNewPlayers() const;

    /* 서버 전용: 인게임 맵으로 출발. 이미 출발 중이면 false. */
    UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Lobby")
    bool StartExpedition();

protected:
    virtual void InitGameState() override;

private:
    AROPGSLobby* GetLobbyGameState() const;

    /* 출발할 인게임 맵 */
    UPROPERTY(EditDefaultsOnly, Category = "Lobby")
    TSoftObjectPtr<UWorld> ExpeditionMap;
};
