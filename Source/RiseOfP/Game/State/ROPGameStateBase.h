// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameStateBase.h>
#include "ROPGameStateBase.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnPlayerStateListChanged, APlayerState* /*PlayerState*/);

/**
 * 로비·인게임 공용 GameState 베이스.
 * PlayerArray에 플레이어가 추가·제거될 때 알린다 (서버·모든 클라이언트, 클라이언트는 PlayerState가 복제되어 오거나 사라질 때).
 * 이 맵의 기본 배경 음악 이름도 여기에 둔다 (DefaultBGMName).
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

public:
    /* 이 맵의 기본 배경 음악 (BGM 표의 행 이름. None = 없음) */
    FName GetDefaultBGMName() const { return DefaultBGMName; }

protected:
    /* 이 맵의 기본 배경 음악 : BGM 표(DT_BGM)의 행 이름. 각 클라이언트의 HUD가 시작할 때 틀고, 보스 음악이 끝나면 이 곡으로 돌아온다.
       비우면 기본 음악 없음. GameState BP(맵 종류)마다 정한다 (복제하지 않는다. 클래스 기본값이라 서버·클라이언트가 같다) */
    UPROPERTY(EditDefaultsOnly, Category = "BGM")
    FName DefaultBGMName;
};
