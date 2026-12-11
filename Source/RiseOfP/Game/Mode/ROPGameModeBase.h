// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameModeBase.h>
#include <GameFramework/PlayerController.h>
#include "ROPGameModeBase.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API AROPGameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
    AROPGameModeBase();

protected:
    /*
     * seamless 이동으로 새 컨트롤러에 교체됐지만 아직 월드에 남아 있는 이전 컨트롤러면 true.
     * 원격 플레이어의 이전 컨트롤러는 클라이언트가 교체를 확인할 때까지 PendingSwapConnection을 달고 월드 목록에 남는다
     * (AGameModeBase::SwapPlayerControllers). 플레이어 수를 셀 때 제외할 것.
     */
    static bool IsSwappedOutPlayerController(const APlayerController* PC) { return PC && PC->PendingSwapConnection; }

private:
    virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
    virtual void HandleSeamlessTravelPlayer(AController*& C) override;
    virtual void PostSeamlessTravel() override;
    virtual void StartToLeaveMap() override;
};
