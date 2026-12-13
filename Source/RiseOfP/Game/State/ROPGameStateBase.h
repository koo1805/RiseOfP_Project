// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameStateBase.h>
#include "ROPGameStateBase.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnPlayerStateListChanged, APlayerState* /*PlayerState*/);

/**
 * 로비·인게임 공용 GameState 베이스.
 * PlayerArray에 플레이어가 추가·제거될 때 알린다 (서버·모든 클라이언트, 클라이언트는 PlayerState가 복제되어 오거나 사라질 때).
 */
UCLASS()
class RISEOFP_API AROPGameStateBase : public AGameStateBase
{
	GENERATED_BODY()

public:
    virtual void AddPlayerState(APlayerState* PlayerState) override;
    virtual void RemovePlayerState(APlayerState* PlayerState) override;

public:
    /* PlayerArray에 추가된 직후 */
    FROPOnPlayerStateListChanged OnPlayerStateAdded;

    /* PlayerArray에서 제거된 직후 */
    FROPOnPlayerStateListChanged OnPlayerStateRemoved;
};
