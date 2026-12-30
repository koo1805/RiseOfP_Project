// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameModeBase.h>
#include <GameFramework/PlayerController.h>
#include "ROPGameModeBase.generated.h"

struct FROPDropItem;
class UROPPlayerSaveComponent;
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

    /* 새 접속을 받는 중인지 (인원은 GameSession이 따로 검사한다) */
    virtual bool IsAcceptingNewPlayers() const { return true; }

protected:
    /*
     * seamless 이동으로 새 컨트롤러에 교체됐지만 아직 월드에 남아 있는 이전 컨트롤러면 true.
     * 원격 플레이어의 이전 컨트롤러는 클라이언트가 교체를 확인할 때까지 PendingSwapConnection을 달고 월드 목록에 남는다
     * (AGameModeBase::SwapPlayerControllers). 플레이어 수를 셀 때 제외할 것.
     */
    static bool IsSwappedOutPlayerController(const APlayerController* PC) { return PC && PC->PendingSwapConnection; }

protected:
    /* 플레이어 데이터를 불러오고 저장하는 컴포넌트 */
    UROPPlayerSaveComponent* GetPlayerSaveComponent() const { return PlayerSaveComponent; }

protected:
    virtual void Logout(AController* Exiting) override;

private:
    virtual void PreLoginAsync(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, const FOnPreLoginCompleteDelegate& OnComplete) override;

    /* PreLoginAsync의 마지막 단계 : 기존 접속 검사를 하고, 통과하면 데이터를 불러온 뒤 접속을 허락한다 */
    void FinishPreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, const FOnPreLoginCompleteDelegate& OnComplete);

    virtual void InitSeamlessTravelPlayer(AController* NewController) override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual FString InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal = TEXT("")) override;
    virtual void HandleSeamlessTravelPlayer(AController*& C) override;
    virtual void PostSeamlessTravel() override;
    virtual void StartToLeaveMap() override;

private:
    /* 플레이어 데이터 불러오기 / 저장 시점 관리 (서버) */
    UPROPERTY(VisibleAnywhere, Category = "PlayerData")
    TObjectPtr<UROPPlayerSaveComponent> PlayerSaveComponent;
};
