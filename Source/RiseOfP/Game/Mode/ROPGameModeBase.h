// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameModeBase.h>
#include <GameFramework/PlayerController.h>
#include "ROPGameModeBase.generated.h"

struct FROPDropItem;
/**
 * 
 */
UCLASS()
class RISEOFP_API AROPGameModeBase : public AGameModeBase
{
	GENERATED_BODY()
	
public:
    AROPGameModeBase();
    
public:
    /* 
     * 게임 규칙이므로 GameMode에 작성
     * 서버 전용: 접속 중인 모든 플레이어에게 같은 양의 에르고를 준다 (나누지 않음, 기절·사망한 플레이어 포함)
     * 몬스터가 사망하는 부분에서 호출하기 위해 public으로 선언
     */
    void GrantErgoToAllPlayers(int32 Amount);
    
    /* 서버 전용: 접속 중인 모든 플레이어에게 같은 아이템을 각각 준다 (나누지 않음, 기절·사망한 플레이어 포함) */
    void GrantItemsToAllPlayers(const TArray<FROPDropItem>& Items);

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
