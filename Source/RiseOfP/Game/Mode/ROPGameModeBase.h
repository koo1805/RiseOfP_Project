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

#pragma region [Travel Motion]
protected:
    /* 접속 중인 모든 플레이어의 캐릭터에게 맵을 떠나는 연출(앉으며 사라짐)을 시작시킨다. 맵 이동은 부른 쪽이 연출 시간 뒤에 한다 */
    void StartTravelDeparture() const;

    /* 떠나는 연출을 시작한 뒤 맵 이동까지의 시간(초). 원작 MT_Teleport_Start를 재생하는 실제 시간. 0이면 연출 없이 바로 이동 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel", meta = (ClampMin = "0.0"))
    float DepartureMotionTime = 4.2f;

    /* 새로 접속한 플레이어도 도착 연출로 나타나게 할지 (맵 이동으로 온 플레이어는 항상 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    bool bPlayArrivalOnLogin = false;

private:
    /* 맵 이동으로 온 플레이어(bPlayArrivalOnLogin이면 새로 접속한 플레이어도)의 첫 캐릭터는 숨긴 채로 스폰한다 → 그 플레이어의 로딩 화면이 닫히면 도착 연출로 나타난다
       (그 밖의 플레이어는 평소처럼 바로 보인다) */
    virtual APawn* SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform) override;

    /* 도착 연출로 나타날, 아직 캐릭터가 없는 플레이어 */
    TSet<TWeakObjectPtr<AController>> ArrivingPlayers;
#pragma endregion

private:
    /* 플레이어 데이터 불러오기 / 저장 시점 관리 (서버) */
    UPROPERTY(VisibleAnywhere, Category = "PlayerData")
    TObjectPtr<UROPPlayerSaveComponent> PlayerSaveComponent;
};
