// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameSession.h>
#include "ROPGameSession.generated.h"

/**
 * 서버 쪽 세션 관리(로비·인게임 GameMode 공용).
 * 백엔드(로컬 / 웹 / EOS)에 의존하는 서버 코드는 이 클래스 안에 모은다.
 * 지금은 로컬 구현: 인원 제한, 진행 단계에 따른 접속 거부, 추방, 로그.
 */
UCLASS()
class RISEOFP_API AROPGameSession : public AGameSession
{
    GENERATED_BODY()

public:
    AROPGameSession();

    virtual void InitOptions(const FString& Options) override;
    virtual FString ApproveLogin(const FString& Options) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void NotifyLogout(const APlayerController* PC) override;
    virtual bool KickPlayer(APlayerController* KickedPlayer, const FText& KickReason) override;

private:
    /* URL 옵션 ?MaxPlayers= 가 없을 때의 최대 인원. (엔진 MaxPlayers는 globalconfig라 설정 파일 값이 우선이므로 여기서 덮는다) */
    UPROPERTY(EditDefaultsOnly, Category = "Session", meta = (ClampMin = "1"))
    int32 DefaultMaxPlayers = 3;
};
