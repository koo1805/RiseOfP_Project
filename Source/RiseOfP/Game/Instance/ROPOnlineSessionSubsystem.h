// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/GameInstanceSubsystem.h>
#include <Interfaces/OnlineSessionInterface.h>
#include "ROPOnlineSessionSubsystem.generated.h"

class IOnlineSubsystem;
class FOnlineSessionSearch;

/* 세션 목록 한 줄(UI 표시용). 서버가 광고한 값(ROPSessionDefines.h)을 풀어 담는다. */
USTRUCT(BlueprintType)
struct FROPOnlineSessionEntry
{
    GENERATED_BODY()

    /* 검색 결과 배열 번호. JoinSession에 넘긴다. */
    UPROPERTY(BlueprintReadOnly, Category = "Online")
    int32 ResultIndex = INDEX_NONE;

    UPROPERTY(BlueprintReadOnly, Category = "Online")
    FString ServerName;

    UPROPERTY(BlueprintReadOnly, Category = "Online")
    FString MapName;

    UPROPERTY(BlueprintReadOnly, Category = "Online")
    int32 PlayerCount = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Online")
    int32 MaxPlayers = 0;

    UPROPERTY(BlueprintReadOnly, Category = "Online")
    int32 PingMs = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnOnlineLoginComplete, bool, bWasSuccessful, const FString&, Error);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnOnlineSessionsFound, bool, bWasSuccessful, const TArray<FROPOnlineSessionEntry>&, Sessions);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FROPOnOnlineJoinComplete, bool, bWasSuccessful, const FString&, Error);

/**
 * 클라이언트 쪽 온라인 세션(EOS) : 로그인 → 세션 검색 → 참가 → 서버 접속.
 * 서버 쪽은 AROPGameSession. 맵을 옮겨도 로그인·검색 결과가 남아야 해서 GameInstance 서브시스템에 둔다.
 *
 *  - 데디케이티드 서버에서는 만들지 않는다.
 *  - 기본 서브시스템은 아직 EOS가 아니다 → EOS는 이름(EOS_SUBSYSTEM)으로 직접 찾는다. 기존 IP 직접 접속·PIE 흐름에는 영향 없음.
 *  - 로그인 방식
 *      명령줄에 -AUTH_TYPE= 이 있으면 그 값으로 (개발 : -AUTH_TYPE=developer -AUTH_LOGIN=localhost:6300 -AUTH_PASSWORD=Player1)
 *      없으면 Epic 계정 브라우저 로그인(accountportal)
 *  - 시험용 콘솔 명령 : ROP.EOS.Login [Type Id Token] / ROP.EOS.Find / ROP.EOS.Join <번호> / ROP.EOS.Leave
 */
UCLASS()
class RISEOFP_API UROPOnlineSessionSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    /* 월드의 GameInstance에서 찾는다. 데디케이티드 서버·GameInstance가 없으면 nullptr. */
    static UROPOnlineSessionSubsystem* Get(const UWorld* World);

public:
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Deinitialize() override;

public:
    /* 명령줄 인자(-AUTH_TYPE 등)가 있으면 그것으로, 없으면 Epic 계정 브라우저 로그인. */
    UFUNCTION(BlueprintCallable, Category = "Online")
    bool Login();

    /* 로그인 방식 직접 지정. 예 : ("developer", "localhost:6300", "Player1"), ("accountportal", "", "") */
    UFUNCTION(BlueprintCallable, Category = "Online")
    bool LoginWithCredentials(const FString& Type, const FString& Id, const FString& Token);

    UFUNCTION(BlueprintPure, Category = "Online")
    bool IsLoggedIn() const;

    /* 로그인한 Epic 계정 표시 이름. 로그인 전이면 빈 문자열. */
    UFUNCTION(BlueprintPure, Category = "Online")
    FString GetLoggedInDisplayName() const;

    /* 접속 가능한 서버 검색. 결과는 OnSessionsFound. */
    UFUNCTION(BlueprintCallable, Category = "Online")
    bool FindSessions();

    UFUNCTION(BlueprintPure, Category = "Online")
    const TArray<FROPOnlineSessionEntry>& GetFoundSessions() const { return FoundSessions; }

    /* 검색 결과 번호로 참가 → 성공하면 그 서버로 접속한다. 결과는 OnJoinComplete. */
    UFUNCTION(BlueprintCallable, Category = "Online")
    bool JoinSession(int32 ResultIndex);

    /* 참가해 있던 온라인 세션 정보를 지운다(메인 메뉴로 돌아왔을 때 등). */
    UFUNCTION(BlueprintCallable, Category = "Online")
    void LeaveSession();

public:
    UPROPERTY(BlueprintAssignable, Category = "Online")
    FROPOnOnlineLoginComplete OnLoginComplete;

    UPROPERTY(BlueprintAssignable, Category = "Online")
    FROPOnOnlineSessionsFound OnSessionsFound;

    UPROPERTY(BlueprintAssignable, Category = "Online")
    FROPOnOnlineJoinComplete OnJoinComplete;

private:
    IOnlineSubsystem* GetEOSSubsystem() const;
    IOnlineSessionPtr GetSessionInterface() const;

    /* 로그인한 사용자 번호(0)가 실제로 로그인됐는지. */
    bool IsLocalUserLoggedIn(const IOnlineSubsystem* OSS) const;

    /* 참가할 검색 결과를 기억했다가, 남아 있던 세션을 지운 뒤 참가한다. */
    void StartJoin();

    /* 접속 문자열("IP:포트")로 서버에 접속한다. */
    bool TravelToConnectString(const FString& ConnectString);

    void FinishJoin(bool bWasSuccessful, const FString& Error);

private:
    void HandleLoginComplete(int32 LocalUserNum, bool bWasSuccessful, const FUniqueNetId& UserId, const FString& Error);
    void HandleFindSessionsComplete(bool bWasSuccessful);
    void HandleDestroyBeforeJoinComplete(FName InSessionName, bool bWasSuccessful);
    void HandleJoinSessionComplete(FName InSessionName, EOnJoinSessionCompleteResult::Type Result);

private:
    TSharedPtr<FOnlineSessionSearch> CurrentSearch;

    UPROPERTY()
    TArray<FROPOnlineSessionEntry> FoundSessions;

    /* 참가 중인 검색 결과 번호. 참가 중이 아니면 INDEX_NONE. */
    int32 PendingJoinIndex = INDEX_NONE;

    FDelegateHandle LoginCompleteHandle;
    FDelegateHandle FindSessionsCompleteHandle;
    FDelegateHandle DestroySessionCompleteHandle;
    FDelegateHandle JoinSessionCompleteHandle;

    bool bLoginInProgress = false;

    /* 한 번에 받을 최대 검색 결과 수. */
    static constexpr int32 MaxSearchResults = 20;
};
