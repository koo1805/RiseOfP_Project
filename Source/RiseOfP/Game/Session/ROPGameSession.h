// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/GameSession.h>
#include <Game/Defines/ROPGameEnums.h>
#include "ROPGameSession.generated.h"

class IOnlineSession;
class FOnlineSessionSettings;

/**
 * 서버 쪽 세션 관리(로비·인게임 GameMode 공용).
 * 백엔드(로컬 / 웹 / EOS)에 의존하는 서버 코드는 이 클래스 안에 모은다.
 *  - 로컬 : 인원 제한, 진행 단계에 따른 접속 거부, 추방, 로그.
 *  - EOS  : 데디케이티드 서버가 시작할 때 세션을 만들고, 접속 가능 여부·인원을 광고한다.
 *           맵을 옮기면(ServerTravel) 이 액터는 새로 생기지만 EOS 세션은 서브시스템에 남는다 → 새 맵에서는 광고 값만 고친다.
 *           데디케이티드 서버(-server)를 -EpicApp=RiseOfPServer 로 띄웠을 때만 동작한다(PIE·리슨 서버·기존 Server.bat은 건너뜀).
 */
UCLASS()
class RISEOFP_API AROPGameSession : public AGameSession
{
    GENERATED_BODY()

public:
    AROPGameSession();

private:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
    virtual void InitOptions(const FString& Options) override;
    virtual FString ApproveLogin(const FString& Options) override;
    virtual void PostLogin(APlayerController* NewPlayer) override;
    virtual void NotifyLogout(const APlayerController* PC) override;
    virtual bool KickPlayer(APlayerController* KickedPlayer, const FText& KickReason) override;
    virtual void RegisterServer() override;

public:
    /* 접속 가능 여부·인원이 바뀌었을 수 있다 → 다음 틱에 광고 값을 다시 계산한다(같은 틱 여러 번 불러도 한 번). */
    void RequestSessionAdvertisementRefresh();

private:
    /* 온라인 세션을 만들고 광고할지. 데디케이티드 서버 + 명령줄 -EpicApp= + EOS 서브시스템이 있을 때만. */
    bool ShouldUseOnlineSession() const;

    TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> GetOnlineSessionInterface() const;

    /* 서버용 EOS 비밀키를 환경 변수(ServerSecretVariable)에서 읽어 EOS 설정에 채운다. EOS를 처음 쓰기 전에 불러야 한다.
     * ini에 적으면 클라이언트 패키지에도 들어가므로 적지 않는다. */
    static void ApplyServerCredentials();

    /* 광고할 값 계산. */
    bool IsJoinableNow() const;
    int32 GetCurrentPlayerCount() const;
    FString GetAdvertisedServerName() const;

private:
    void CreateOnlineSession();

    /* 지금 상태로 광고 값을 계산해 바뀐 것이 있으면 UpdateSession. */
    void RefreshSessionAdvertisement();

    /* 광고 값을 세션 설정에 넣는다. 값이 그대로면 false. */
    bool ApplyAdvertisement(FOnlineSessionSettings& Settings) const;

private:
    void OnCreateOnlineSessionComplete(FName InSessionName, bool bWasSuccessful);
    void OnUpdateOnlineSessionComplete(FName InSessionName, bool bWasSuccessful);

private:
    UFUNCTION()
    void HandleLobbyPhaseChanged(EROPLobbyPhase NewPhase, EROPLobbyPhase OldPhase);

private:
    FDelegateHandle CreateSessionCompleteHandle;
    FDelegateHandle UpdateSessionCompleteHandle;

    /* 만드는 중(완료 전)에 광고 갱신 요청이 오면 완료 뒤 한 번 더 갱신한다. */
    bool bCreatingOnlineSession = false;
    bool bRefreshAfterCreate = false;

    /* 다음 틱 갱신이 이미 예약됐는지. */
    bool bRefreshScheduled = false;

    static constexpr const TCHAR* ServerSecretVariable = TEXT("ROP_EOS_SERVER_SECRET");

private:
    /* URL 옵션 ?MaxPlayers= 가 없을 때의 최대 인원. (엔진 MaxPlayers는 globalconfig라 설정 파일 값이 우선이므로 여기서 덮는다) */
    UPROPERTY(EditDefaultsOnly, Category = "Session", meta = (ClampMin = "1"))
    int32 DefaultMaxPlayers = 3;
};
