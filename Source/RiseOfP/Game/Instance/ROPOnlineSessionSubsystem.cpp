// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPOnlineSessionSubsystem.h"
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <GameFramework/PlayerController.h>
#include <HAL/IConsoleManager.h>
#include <OnlineSubsystem.h>
#include <OnlineSubsystemNames.h>
#include <OnlineSubsystemUtils.h>
#include <OnlineSessionSettings.h>
#include <Online/OnlineSessionNames.h>
#include <Interfaces/OnlineIdentityInterface.h>
#include <Game/Session/ROPEOSIdToken.h>
#include <Game/Session/ROPSessionDefines.h>
#include <Player/Controller/ROPPCMainMenu.h>
#include <GlobalDefines/ROPLogDefines.h>

namespace
{
    /* 시험용 콘솔 명령. 입력한 창(월드)의 GameInstance 서브시스템을 찾아 부른다. */
    FAutoConsoleCommandWithWorldAndArgs GROPEOSLoginCommand(
        TEXT("ROP.EOS.Login"),
        TEXT("EOS 로그인. 인자 없음 = 명령줄(-AUTH_TYPE 등) 또는 브라우저 로그인 / ROP.EOS.Login developer localhost:6300 Player1"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (UROPOnlineSessionSubsystem* Subsystem = UROPOnlineSessionSubsystem::Get(World))
            {
                if (Args.Num() >= 1)
                {
                    Subsystem->LoginWithCredentials(Args[0], Args.IsValidIndex(1) ? Args[1] : FString(), Args.IsValidIndex(2) ? Args[2] : FString());
                }
                else
                {
                    Subsystem->Login();
                }
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs GROPEOSFindCommand(
        TEXT("ROP.EOS.Find"),
        TEXT("접속 가능한 EOS 세션(서버) 검색"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (UROPOnlineSessionSubsystem* Subsystem = UROPOnlineSessionSubsystem::Get(World))
            {
                Subsystem->FindSessions();
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs GROPEOSJoinCommand(
        TEXT("ROP.EOS.Join"),
        TEXT("검색 결과 번호로 참가 후 접속. 예 : ROP.EOS.Join 0"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (UROPOnlineSessionSubsystem* Subsystem = UROPOnlineSessionSubsystem::Get(World))
            {
                Subsystem->JoinSession(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 0);
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs GROPEOSLeaveCommand(
        TEXT("ROP.EOS.Leave"),
        TEXT("참가해 있던 EOS 세션 정보를 지운다"),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            if (UROPOnlineSessionSubsystem* Subsystem = UROPOnlineSessionSubsystem::Get(World))
            {
                Subsystem->LeaveSession();
            }
        }));
}

UROPOnlineSessionSubsystem* UROPOnlineSessionSubsystem::Get(const UWorld* World)
{
    const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
    return GameInstance ? GameInstance->GetSubsystem<UROPOnlineSessionSubsystem>() : nullptr;
}

bool UROPOnlineSessionSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    /* 클라이언트 전용. 데디케이티드 서버의 세션은 AROPGameSession이 맡는다 */
    return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

void UROPOnlineSessionSubsystem::Deinitialize()
{
    if (IOnlineSubsystem* OSS = GetEOSSubsystem())
    {
        if (const IOnlineIdentityPtr Identity = OSS->GetIdentityInterface())
        {
            Identity->ClearOnLoginCompleteDelegate_Handle(0, LoginCompleteHandle);
        }

        if (const IOnlineSessionPtr Sessions = OSS->GetSessionInterface())
        {
            Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
            Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
            Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
        }
    }

    Super::Deinitialize();
}

bool UROPOnlineSessionSubsystem::Login()
{
    FString AuthType;
    if (FParse::Value(FCommandLine::Get(), TEXT("AUTH_TYPE="), AuthType) && !AuthType.IsEmpty())
    {
        FString LoginId;
        FString Password;
        FParse::Value(FCommandLine::Get(), TEXT("AUTH_LOGIN="), LoginId);
        FParse::Value(FCommandLine::Get(), TEXT("AUTH_PASSWORD="), Password);
        return LoginWithCredentials(AuthType, LoginId, Password);
    }

    return LoginWithCredentials(TEXT("accountportal"), FString(), FString());
}

bool UROPOnlineSessionSubsystem::LoginWithCredentials(const FString& Type, const FString& Id, const FString& Token)
{
    IOnlineSubsystem* OSS = GetEOSSubsystem();
    const IOnlineIdentityPtr Identity = OSS ? OSS->GetIdentityInterface() : nullptr;
    if (!Identity.IsValid())
    {
        UE_LOG(LogROPGame, Error, TEXT("[EOS] Login failed : EOS subsystem unavailable (is OnlineSubsystemEOS enabled?)"));
        OnLoginComplete.Broadcast(false, TEXT("EOS unavailable"));
        return false;
    }

    if (IsLocalUserLoggedIn(OSS))
    {
        UE_LOG(LogROPGame, Log, TEXT("[EOS] Already logged in : %s"), *GetLoggedInDisplayName());
        OnLoginComplete.Broadcast(true, FString());
        return true;
    }

    if (bLoginInProgress)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Login already in progress."));
        return false;
    }

    Identity->ClearOnLoginCompleteDelegate_Handle(0, LoginCompleteHandle);
    LoginCompleteHandle = Identity->AddOnLoginCompleteDelegate_Handle(0,
        FOnLoginCompleteDelegate::CreateUObject(this, &UROPOnlineSessionSubsystem::HandleLoginComplete));

    bLoginInProgress = true;
    UE_LOG(LogROPGame, Log, TEXT("[EOS] Login start : Type[%s], Id[%s]"), *Type, *Id);

    if (!Identity->Login(0, FOnlineAccountCredentials(Type, Id, Token)))
    {
        /* 즉시 실패해도 완료 델리게이트가 불린다(OSS EOS) → 여기서는 상태만 정리 */
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Login call returned false."));
    }

    return true;
}

bool UROPOnlineSessionSubsystem::IsLoggedIn() const
{
    return IsLocalUserLoggedIn(GetEOSSubsystem());
}

FString UROPOnlineSessionSubsystem::GetLoggedInDisplayName() const
{
    const IOnlineSubsystem* OSS = GetEOSSubsystem();
    const IOnlineIdentityPtr Identity = OSS ? OSS->GetIdentityInterface() : nullptr;
    return Identity.IsValid() && IsLocalUserLoggedIn(OSS) ? Identity->GetPlayerNickname(0) : FString();
}

bool UROPOnlineSessionSubsystem::FindSessions()
{
    const IOnlineSessionPtr Sessions = GetSessionInterface();
    if (!Sessions.IsValid())
    {
        UE_LOG(LogROPGame, Error, TEXT("[EOS] Find failed : EOS session interface unavailable."));
        OnSessionsFound.Broadcast(false, FoundSessions);
        return false;
    }

    if (!IsLoggedIn())
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Find failed : not logged in (run ROP.EOS.Login first)."));
        OnSessionsFound.Broadcast(false, FoundSessions);
        return false;
    }

    if (PendingJoinIndex != INDEX_NONE)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Find ignored : join in progress."));
        return false;
    }

    CurrentSearch = MakeShared<FOnlineSessionSearch>();
    CurrentSearch->bIsLanQuery = false;
    CurrentSearch->MaxSearchResults = MaxSearchResults;
    CurrentSearch->QuerySettings.Set(ROPSession::BucketKey, ROPSession::BucketValue, EOnlineComparisonOp::Equals);
    CurrentSearch->QuerySettings.Set(ROPSession::GameKey, ROPSession::GameValue, EOnlineComparisonOp::Equals);
    CurrentSearch->QuerySettings.Set(ROPSession::JoinableKey, true, EOnlineComparisonOp::Equals);

    Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
    FindSessionsCompleteHandle = Sessions->AddOnFindSessionsCompleteDelegate_Handle(
        FOnFindSessionsCompleteDelegate::CreateUObject(this, &UROPOnlineSessionSubsystem::HandleFindSessionsComplete));

    UE_LOG(LogROPGame, Log, TEXT("[EOS] Find sessions start."));
    return Sessions->FindSessions(0, CurrentSearch.ToSharedRef());
}

bool UROPOnlineSessionSubsystem::JoinSession(int32 ResultIndex)
{
    if (!CurrentSearch.IsValid() || !CurrentSearch->SearchResults.IsValidIndex(ResultIndex))
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Join failed : invalid result index %d (run ROP.EOS.Find first)."), ResultIndex);
        OnJoinComplete.Broadcast(false, TEXT("Invalid result index"));
        return false;
    }

    if (PendingJoinIndex != INDEX_NONE)
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Join ignored : another join in progress."));
        return false;
    }

    PendingJoinIndex = ResultIndex;
    StartJoin();
    return true;
}

void UROPOnlineSessionSubsystem::LeaveSession()
{
    const IOnlineSessionPtr Sessions = GetSessionInterface();
    if (Sessions.IsValid() && Sessions->GetNamedSession(NAME_GameSession))
    {
        UE_LOG(LogROPGame, Log, TEXT("[EOS] Leaving session."));
        Sessions->DestroySession(NAME_GameSession);
    }
}

IOnlineSubsystem* UROPOnlineSessionSubsystem::GetEOSSubsystem() const
{
    const UGameInstance* GameInstance = GetGameInstance();
    return Online::GetSubsystem(GameInstance ? GameInstance->GetWorld() : nullptr, EOS_SUBSYSTEM);
}

IOnlineSessionPtr UROPOnlineSessionSubsystem::GetSessionInterface() const
{
    IOnlineSubsystem* OSS = GetEOSSubsystem();
    return OSS ? OSS->GetSessionInterface() : nullptr;
}

bool UROPOnlineSessionSubsystem::IsLocalUserLoggedIn(const IOnlineSubsystem* OSS) const
{
    const IOnlineIdentityPtr Identity = OSS ? OSS->GetIdentityInterface() : nullptr;
    return Identity.IsValid() && Identity->GetLoginStatus(0) == ELoginStatus::LoggedIn;
}

void UROPOnlineSessionSubsystem::StartJoin()
{
    const IOnlineSessionPtr Sessions = GetSessionInterface();
    if (!Sessions.IsValid())
    {
        FinishJoin(false, TEXT("EOS session interface unavailable"));
        return;
    }

    /* 이전에 참가했던 세션 정보가 남아 있으면 OSS가 두 번 참가를 막는다 → 먼저 지운다 */
    if (Sessions->GetNamedSession(NAME_GameSession))
    {
        UE_LOG(LogROPGame, Log, TEXT("[EOS] Destroying previous session before join."));
        Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
        DestroySessionCompleteHandle = Sessions->AddOnDestroySessionCompleteDelegate_Handle(
            FOnDestroySessionCompleteDelegate::CreateUObject(this, &UROPOnlineSessionSubsystem::HandleDestroyBeforeJoinComplete));
        Sessions->DestroySession(NAME_GameSession);
        return;
    }

    const FOnlineSessionSearchResult& Result = CurrentSearch->SearchResults[PendingJoinIndex];

    Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
    JoinSessionCompleteHandle = Sessions->AddOnJoinSessionCompleteDelegate_Handle(
        FOnJoinSessionCompleteDelegate::CreateUObject(this, &UROPOnlineSessionSubsystem::HandleJoinSessionComplete));

    UE_LOG(LogROPGame, Log, TEXT("[EOS] Join start : index %d, SessionId[%s]"), PendingJoinIndex, *Result.GetSessionIdStr());

    if (!Sessions->JoinSession(0, NAME_GameSession, Result))
    {
        Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
        FinishJoin(false, TEXT("JoinSession call failed"));
    }
}

bool UROPOnlineSessionSubsystem::TravelToConnectString(const FString& ConnectString)
{
    FString Host;
    FString PortString;
    if (!ConnectString.Split(TEXT(":"), &Host, &PortString, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
    {
        UE_LOG(LogROPGame, Error, TEXT("[EOS] Invalid connect string : %s"), *ConnectString);
        return false;
    }

    /* OSS EOS는 주소를 "[192.168.0.3]:9514"처럼 대괄호로 감싸서 준다 → 기존 주소 검사(영숫자·점·하이픈)를 통과하게 벗긴다 */
    Host.TrimStartAndEndInline();
    if (Host.StartsWith(TEXT("[")) && Host.EndsWith(TEXT("]")))
    {
        Host = Host.Mid(1, Host.Len() - 2);
    }

    const UGameInstance* GameInstance = GetGameInstance();
    APlayerController* PC = GameInstance ? GameInstance->GetFirstLocalPlayerController() : nullptr;
    if (!PC)
    {
        UE_LOG(LogROPGame, Error, TEXT("[EOS] No local player controller to travel."));
        return false;
    }

    /* 메인 메뉴면 기존 접속 함수(주소·이름 검사 + PlayerCustomName)를 그대로 쓴다 */
    if (AROPPCMainMenu* MainMenuPC = Cast<AROPPCMainMenu>(PC))
    {
        FString PlayerName = GetLoggedInDisplayName();
        if (PlayerName.IsEmpty())
        {
            PlayerName = TEXT("Player");
        }

        return MainMenuPC->ConnectToServer(Host, FCString::Atoi(*PortString), PlayerName);
    }

    PC->ClientTravel(ConnectString + FROPEOSIdToken::MakeLoginOptions(PC->GetWorld()), TRAVEL_Absolute);
    return true;
}

void UROPOnlineSessionSubsystem::FinishJoin(bool bWasSuccessful, const FString& Error)
{
    PendingJoinIndex = INDEX_NONE;

    if (bWasSuccessful)
    {
        UE_LOG(LogROPGame, Log, TEXT("[EOS] Join complete, traveling."));
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Join failed : %s"), *Error);
    }

    OnJoinComplete.Broadcast(bWasSuccessful, Error);
}

void UROPOnlineSessionSubsystem::HandleLoginComplete(int32 LocalUserNum, bool bWasSuccessful, const FUniqueNetId& UserId, const FString& Error)
{
    bLoginInProgress = false;

    if (IOnlineSubsystem* OSS = GetEOSSubsystem())
    {
        if (const IOnlineIdentityPtr Identity = OSS->GetIdentityInterface())
        {
            Identity->ClearOnLoginCompleteDelegate_Handle(0, LoginCompleteHandle);
        }
    }

    if (bWasSuccessful)
    {
        UE_LOG(LogROPGame, Log, TEXT("[EOS] Login success : %s (%s)"), *GetLoggedInDisplayName(), *UserId.ToString());
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("[EOS] Login failed : %s"), *Error);
    }

    OnLoginComplete.Broadcast(bWasSuccessful, Error);
}

void UROPOnlineSessionSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
    if (const IOnlineSessionPtr Sessions = GetSessionInterface())
    {
        Sessions->ClearOnFindSessionsCompleteDelegate_Handle(FindSessionsCompleteHandle);
    }

    FoundSessions.Reset();

    if (bWasSuccessful && CurrentSearch.IsValid())
    {
        for (int32 Index = 0; Index < CurrentSearch->SearchResults.Num(); ++Index)
        {
            const FOnlineSessionSearchResult& Result = CurrentSearch->SearchResults[Index];
            const FOnlineSessionSettings& Settings = Result.Session.SessionSettings;

            FROPOnlineSessionEntry& Entry = FoundSessions.AddDefaulted_GetRef();
            Entry.ResultIndex = Index;
            Entry.MaxPlayers = Settings.NumPublicConnections;
            Entry.PingMs = Result.PingInMs;
            Settings.Get(ROPSession::ServerNameKey, Entry.ServerName);
            Settings.Get(SETTING_MAPNAME, Entry.MapName);

            /*
             * EOS는 정수 속성을 int64로 돌려준다 (서버가 int32로 넣어도). Settings.Get(int32)는 타입이 달라 실패하고 0으로 남는다.
             * Settings.Get(int64)는 엔진이 내보내지 않아 링크가 안 된다 → 값을 직접 꺼내 타입별로 읽는다.
             */
            if (const FOnlineSessionSetting* PlayerCountSetting = Settings.Settings.Find(ROPSession::PlayerCountKey))
            {
                if (PlayerCountSetting->Data.GetType() == EOnlineKeyValuePairDataType::Int64)
                {
                    int64 PlayerCount = 0;
                    PlayerCountSetting->Data.GetValue(PlayerCount);
                    Entry.PlayerCount = static_cast<int32>(PlayerCount);
                }
                else
                {
                    PlayerCountSetting->Data.GetValue(Entry.PlayerCount);
                }
            }

            UE_LOG(LogROPGame, Log, TEXT("[EOS]   [%d] %s, Map[%s], Players[%d/%d], SessionId[%s]"),
                Index, *Entry.ServerName, *Entry.MapName, Entry.PlayerCount, Entry.MaxPlayers, *Result.GetSessionIdStr());
        }
    }

    UE_LOG(LogROPGame, Log, TEXT("[EOS] Find sessions complete : Success[%d], Found[%d]"), bWasSuccessful, FoundSessions.Num());
    OnSessionsFound.Broadcast(bWasSuccessful, FoundSessions);
}

void UROPOnlineSessionSubsystem::HandleDestroyBeforeJoinComplete(FName InSessionName, bool bWasSuccessful)
{
    if (InSessionName != NAME_GameSession)
    {
        return;
    }

    if (const IOnlineSessionPtr Sessions = GetSessionInterface())
    {
        Sessions->ClearOnDestroySessionCompleteDelegate_Handle(DestroySessionCompleteHandle);
    }

    if (PendingJoinIndex == INDEX_NONE)
    {
        return;
    }

    if (!bWasSuccessful)
    {
        FinishJoin(false, TEXT("Failed to destroy previous session"));
        return;
    }

    StartJoin();
}

void UROPOnlineSessionSubsystem::HandleJoinSessionComplete(FName InSessionName, EOnJoinSessionCompleteResult::Type Result)
{
    if (InSessionName != NAME_GameSession)
    {
        return;
    }

    const IOnlineSessionPtr Sessions = GetSessionInterface();
    if (Sessions.IsValid())
    {
        Sessions->ClearOnJoinSessionCompleteDelegate_Handle(JoinSessionCompleteHandle);
    }

    if (Result != EOnJoinSessionCompleteResult::Success)
    {
        FinishJoin(false, FString::Printf(TEXT("JoinSession result %s"), LexToString(Result)));
        return;
    }

    FString ConnectString;
    if (!Sessions.IsValid() || !Sessions->GetResolvedConnectString(NAME_GameSession, ConnectString))
    {
        FinishJoin(false, TEXT("Could not resolve connect string"));
        return;
    }

    UE_LOG(LogROPGame, Log, TEXT("[EOS] Connect string : %s"), *ConnectString);

    if (!TravelToConnectString(ConnectString))
    {
        LeaveSession();
        FinishJoin(false, TEXT("Travel failed"));
        return;
    }

    FinishJoin(true, FString());
}
