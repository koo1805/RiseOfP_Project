// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGameSession.h"
#include <GameFramework/PlayerController.h>
#include <GameFramework/PlayerState.h>
#include <Kismet/GameplayStatics.h>
#include <TimerManager.h>
#include <HAL/PlatformMisc.h>
#include <EOSSettings.h>
#include <OnlineSubsystem.h>
#include <OnlineSubsystemNames.h>
#include <OnlineSubsystemUtils.h>
#include <OnlineSessionSettings.h>
#include <Online/OnlineSessionNames.h>
#include <Interfaces/OnlineSessionInterface.h>
#include <Game/Mode/Lobby/ROPGMLobby.h>
#include <Game/Mode/InGame/ROPGMInGame.h>
#include <Game/State/Lobby/ROPGSLobby.h>
#include <Game/Session/ROPSessionDefines.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPGameSession::AROPGameSession()
{
}

void AROPGameSession::BeginPlay()
{
    Super::BeginPlay();

    /* GameState는 RegisterServer(InitGame) 뒤에 생긴다 → 로비 단계 변경은 여기서 구독 */
    if (AROPGSLobby* LobbyGS = GetWorld() ? GetWorld()->GetGameState<AROPGSLobby>() : nullptr)
    {
        LobbyGS->OnLobbyPhaseChanged.AddUniqueDynamic(this, &AROPGameSession::HandleLobbyPhaseChanged);
    }

    RequestSessionAdvertisementRefresh();
}

void AROPGameSession::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    /* EOS 세션을 쓰는 서버가 아니면 EOS를 건드리지 않는다(PIE·기존 Server.bat에서 EOS 인스턴스를 새로 만들지 않게) */
    const TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions = ShouldUseOnlineSession() ? GetOnlineSessionInterface() : nullptr;
    if (Sessions.IsValid())
    {
        Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
        Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateSessionCompleteHandle);

        /*
         * 맵 이동(LevelTransition)에서는 세션을 유지한다 → 서버 프로그램이 끝날 때만 지운다.
         * 종료 중이라 완료를 기다릴 수 없다(못 지우면 EOS가 시간이 지나 스스로 정리).
         */
        if (EndPlayReason == EEndPlayReason::Quit && Sessions->GetNamedSession(SessionName))
        {
            ROP_LOG(LogROPGame, Log, TEXT("Destroying online session on shutdown : %s"), *SessionName.ToString());
            Sessions->DestroySession(SessionName);
        }
    }

    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearAllTimersForObject(this);
    }

    Super::EndPlay(EndPlayReason);
}

void AROPGameSession::InitOptions(const FString& Options)
{
    Super::InitOptions(Options);

    ApplyServerCredentials();

    if (!UGameplayStatics::HasOption(Options, TEXT("MaxPlayers")))
    {
        MaxPlayers = DefaultMaxPlayers;
    }

    ROP_LOG(LogROPGame, Log, TEXT("MaxPlayers : %d"), MaxPlayers);
}

FString AROPGameSession::ApproveLogin(const FString& Options)
{
    /* 인원 초과 등 엔진 기본 검사 */
    FString ErrorMessage = Super::ApproveLogin(Options);
    if (!ErrorMessage.IsEmpty())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Login rejected : %s"), *ErrorMessage);
        return ErrorMessage;
    }

    UWorld* World = GetWorld();
    if (const AROPGMLobby* LobbyGM = World ? World->GetAuthGameMode<AROPGMLobby>() : nullptr)
    {
        if (!LobbyGM->IsAcceptingNewPlayers())
        {
            ErrorMessage = TEXT("Lobby is departing to the expedition.");
        }
    }
    else if (const AROPGMInGame* InGameGM = World ? World->GetAuthGameMode<AROPGMInGame>() : nullptr)
    {
        if (!InGameGM->IsAcceptingNewPlayers())
        {
            ErrorMessage = TEXT("Expedition map does not accept new connections.");
        }
    }

    if (!ErrorMessage.IsEmpty())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Login rejected : %s"), *ErrorMessage);
    }

    return ErrorMessage;
}

void AROPGameSession::PostLogin(APlayerController* NewPlayer)
{
    Super::PostLogin(NewPlayer);

    ROP_LOG(LogROPGame, Log, TEXT("Player joined : %s"),
        NewPlayer && NewPlayer->PlayerState ? *NewPlayer->PlayerState->GetPlayerName() : TEXT("None"));

    RequestSessionAdvertisementRefresh();
}

void AROPGameSession::NotifyLogout(const APlayerController* PC)
{
    ROP_LOG(LogROPGame, Log, TEXT("Player left : %s"),
        PC && PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("None"));

    Super::NotifyLogout(PC);

    /* 나가는 컨트롤러는 아직 월드에 남아 있다 → 다음 틱에 센다 */
    RequestSessionAdvertisementRefresh();
}

bool AROPGameSession::KickPlayer(APlayerController* KickedPlayer, const FText& KickReason)
{
    ROP_LOG(LogROPGame, Warning, TEXT("Kick : %s, Reason[%s]"),
        KickedPlayer && KickedPlayer->PlayerState ? *KickedPlayer->PlayerState->GetPlayerName() : *GetNameSafe(KickedPlayer),
        *KickReason.ToString());

    return Super::KickPlayer(KickedPlayer, KickReason);
}

void AROPGameSession::RegisterServer()
{
    /*
     * 엔진은 InitGame에서 기본 서브시스템에 세션이 없을 때 이 함수를 부른다.
     * 기본 서브시스템은 EOS가 아니므로 맵을 옮길 때마다 불린다 → EOS 세션이 이미 있으면 광고 값만 고친다.
     */
    if (!ShouldUseOnlineSession())
    {
        ROP_LOG(LogROPGame, Log, TEXT("Online session skipped (not a dedicated server or EOS unavailable)."));
        return;
    }

    const TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions = GetOnlineSessionInterface();
    if (Sessions->GetNamedSession(SessionName))
    {
        ROP_LOG(LogROPGame, Log, TEXT("Online session already exists : %s"), *SessionName.ToString());
        RequestSessionAdvertisementRefresh();
        return;
    }

    CreateOnlineSession();
}

void AROPGameSession::RequestSessionAdvertisementRefresh()
{
    UWorld* World = GetWorld();
    if (bRefreshScheduled || !World || !ShouldUseOnlineSession())
    {
        return;
    }

    bRefreshScheduled = true;
    World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        bRefreshScheduled = false;
        RefreshSessionAdvertisement();
    }));
}

void AROPGameSession::ApplyServerCredentials()
{
    FString EpicApp;
    if (!IsRunningDedicatedServer() || !FParse::Value(FCommandLine::Get(), TEXT("EpicApp="), EpicApp) || EpicApp.IsEmpty())
    {
        return;
    }

    FArtifactSettings* Artifact = GetMutableDefault<UEOSSettings>()->Artifacts.FindByPredicate([&EpicApp](const FArtifactSettings& Element)
    {
        return Element.ArtifactName == EpicApp;
    });

    /* 맵을 옮길 때마다 불린다 → 이미 채웠으면 그대로 둔다 */
    if (!Artifact || !Artifact->ClientSecret.IsEmpty())
    {
        return;
    }

    const FString Secret = FPlatformMisc::GetEnvironmentVariable(ServerSecretVariable).TrimStartAndEnd();
    if (Secret.IsEmpty())
    {
        UE_LOG(LogROPGame, Error, TEXT("[EOS] Server secret missing : set environment variable %s before starting the server."), ServerSecretVariable);
        return;
    }

    Artifact->ClientSecret = Secret;
    UE_LOG(LogROPGame, Log, TEXT("[EOS] Server credentials loaded from environment : %s"), *EpicApp);
}

bool AROPGameSession::ShouldUseOnlineSession() const
{
    /*
     * 서버용 EOS 자격 증명(-EpicApp=RiseOfPServer)으로 띄운 데디케이티드 서버만 세션을 만든다.
     * 기존 Server.bat(-EpicApp 없음)은 EOS를 건드리지 않는다 → 클라이언트용 자격 증명으로 생성을 시도하다 실패 로그를 남기지 않게.
     */
    FString EpicApp;
    if (!IsRunningDedicatedServer() || !FParse::Value(FCommandLine::Get(), TEXT("EpicApp="), EpicApp) || EpicApp.IsEmpty())
    {
        return false;
    }

    return GetOnlineSessionInterface().IsValid();
}

TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> AROPGameSession::GetOnlineSessionInterface() const
{
    return Online::GetSessionInterface(GetWorld(), EOS_SUBSYSTEM);
}

bool AROPGameSession::IsJoinableNow() const
{
    const UWorld* World = GetWorld();
    const AROPGMLobby* LobbyGM = World ? World->GetAuthGameMode<AROPGMLobby>() : nullptr;

    /* 새 접속은 로비(호텔)에서만 받는다. 인게임 맵은 seamless 이동으로만 들어간다 */
    if (!LobbyGM)
    {
        return false;
    }

    /* 로비 GameState가 아직 없으면(InitGame 단계) 단계를 알 수 없다 → 막 열린 서버이므로 받는다 */
    if (World->GetGameState() && !LobbyGM->IsAcceptingNewPlayers())
    {
        return false;
    }

    return GetCurrentPlayerCount() < MaxPlayers;
}

int32 AROPGameSession::GetCurrentPlayerCount() const
{
    int32 Count = 0;

    if (const UWorld* World = GetWorld())
    {
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            const APlayerController* PC = It->Get();
            /* seamless 이동으로 교체됐지만 아직 남아 있는 이전 컨트롤러(AROPGameModeBase::IsSwappedOutPlayerController와 같은 판정)는 세지 않는다 */
            if (!PC || !PC->PlayerState || PC->PlayerState->IsABot() || PC->PendingSwapConnection)
            {
                continue;
            }

            /* 로그아웃 처리 중인 컨트롤러(연결이 끊김)는 세지 않는다 */
            if (!PC->IsLocalController() && !PC->GetNetConnection())
            {
                continue;
            }

            ++Count;
        }
    }

    return Count;
}

FString AROPGameSession::GetAdvertisedServerName() const
{
    FString ServerName;
    if (!FParse::Value(FCommandLine::Get(), TEXT("ServerName="), ServerName) || ServerName.IsEmpty())
    {
        ServerName = FString::Printf(TEXT("%s's Server"), FPlatformProcess::ComputerName());
    }

    return ServerName;
}

void AROPGameSession::CreateOnlineSession()
{
    const TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions = GetOnlineSessionInterface();
    if (!Sessions.IsValid() || bCreatingOnlineSession)
    {
        return;
    }

    FOnlineSessionSettings Settings;
    Settings.NumPublicConnections = MaxPlayers;
    Settings.NumPrivateConnections = 0;
    Settings.bIsDedicated = true;
    Settings.bIsLANMatch = false;
    Settings.bShouldAdvertise = true;
    Settings.bAllowJoinInProgress = true;
    Settings.bAllowInvites = false;
    Settings.bUsesPresence = false;
    Settings.bAllowJoinViaPresence = false;
    Settings.bAllowJoinViaPresenceFriendsOnly = false;
    Settings.bUseLobbiesIfAvailable = false;
    Settings.Set(ROPSession::BucketKey, ROPSession::BucketValue, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(ROPSession::GameKey, ROPSession::GameValue, EOnlineDataAdvertisementType::ViaOnlineService);
    ApplyAdvertisement(Settings);

    Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
    CreateSessionCompleteHandle = Sessions->AddOnCreateSessionCompleteDelegate_Handle(
        FOnCreateSessionCompleteDelegate::CreateUObject(this, &AROPGameSession::OnCreateOnlineSessionComplete));

    bCreatingOnlineSession = true;
    bRefreshAfterCreate = false;

    ROP_LOG(LogROPGame, Log, TEXT("Creating online session : %s, MaxPlayers[%d], Port[%d], ServerName[%s]"),
        *SessionName.ToString(), MaxPlayers, FURL::UrlConfig.DefaultPort, *GetAdvertisedServerName());

    /* 데디케이티드 서버는 로그인한 사용자가 없다 → 호스트 번호 0(EOS가 서버 자격 증명으로 만든다) */
    if (!Sessions->CreateSession(0, SessionName, Settings))
    {
        ROP_LOG(LogROPGame, Error, TEXT("CreateSession failed to start : %s"), *SessionName.ToString());
        Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
        bCreatingOnlineSession = false;
        RegisterServerFailed();
    }
}

void AROPGameSession::RefreshSessionAdvertisement()
{
    const TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions = GetOnlineSessionInterface();
    if (!Sessions.IsValid())
    {
        return;
    }

    if (bCreatingOnlineSession)
    {
        bRefreshAfterCreate = true;
        return;
    }

    FOnlineSessionSettings* Settings = Sessions->GetSessionSettings(SessionName);
    if (!Settings)
    {
        return;
    }

    if (!ApplyAdvertisement(*Settings))
    {
        return;
    }

    bool bJoinable = false;
    int32 PlayerCount = 0;
    Settings->Get(ROPSession::JoinableKey, bJoinable);
    Settings->Get(ROPSession::PlayerCountKey, PlayerCount);
    ROP_LOG(LogROPGame, Log, TEXT("Updating online session : Joinable[%d], Players[%d/%d]"), bJoinable, PlayerCount, MaxPlayers);

    Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateSessionCompleteHandle);
    UpdateSessionCompleteHandle = Sessions->AddOnUpdateSessionCompleteDelegate_Handle(
        FOnUpdateSessionCompleteDelegate::CreateUObject(this, &AROPGameSession::OnUpdateOnlineSessionComplete));

    Sessions->UpdateSession(SessionName, *Settings, true);
}

bool AROPGameSession::ApplyAdvertisement(FOnlineSessionSettings& Settings) const
{
    const UWorld* World = GetWorld();
    const FString MapName = World ? UWorld::RemovePIEPrefix(World->GetMapName()) : FString();
    const bool bJoinable = IsJoinableNow();
    const int32 PlayerCount = GetCurrentPlayerCount();
    const FString ServerName = GetAdvertisedServerName();

    FString OldMapName;
    FString OldServerName;
    bool bOldJoinable = false;
    int32 OldPlayerCount = -1;
    const bool bHadMap = Settings.Get(SETTING_MAPNAME, OldMapName);
    const bool bHadJoinable = Settings.Get(ROPSession::JoinableKey, bOldJoinable);
    const bool bHadPlayers = Settings.Get(ROPSession::PlayerCountKey, OldPlayerCount);
    const bool bHadServerName = Settings.Get(ROPSession::ServerNameKey, OldServerName);

    const bool bChanged = !bHadMap || OldMapName != MapName
        || !bHadJoinable || bOldJoinable != bJoinable
        || !bHadPlayers || OldPlayerCount != PlayerCount
        || !bHadServerName || OldServerName != ServerName;

    if (!bChanged)
    {
        return false;
    }

    Settings.Set(SETTING_MAPNAME, MapName, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(ROPSession::JoinableKey, bJoinable, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(ROPSession::PlayerCountKey, PlayerCount, EOnlineDataAdvertisementType::ViaOnlineService);
    Settings.Set(ROPSession::ServerNameKey, ServerName, EOnlineDataAdvertisementType::ViaOnlineService);
    return true;
}

void AROPGameSession::OnCreateOnlineSessionComplete(FName InSessionName, bool bWasSuccessful)
{
    if (InSessionName != SessionName)
    {
        return;
    }

    if (const TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions = GetOnlineSessionInterface())
    {
        Sessions->ClearOnCreateSessionCompleteDelegate_Handle(CreateSessionCompleteHandle);
    }

    bCreatingOnlineSession = false;

    if (!bWasSuccessful)
    {
        ROP_LOG(LogROPGame, Error, TEXT("Online session creation failed : %s (check EOS artifact / -EpicApp=RiseOfPServer)"), *InSessionName.ToString());
        RegisterServerFailed();
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Online session created : %s"), *InSessionName.ToString());

    if (bRefreshAfterCreate)
    {
        bRefreshAfterCreate = false;
        RefreshSessionAdvertisement();
    }
}

void AROPGameSession::OnUpdateOnlineSessionComplete(FName InSessionName, bool bWasSuccessful)
{
    if (InSessionName != SessionName)
    {
        return;
    }

    if (const TSharedPtr<IOnlineSession, ESPMode::ThreadSafe> Sessions = GetOnlineSessionInterface())
    {
        Sessions->ClearOnUpdateSessionCompleteDelegate_Handle(UpdateSessionCompleteHandle);
    }

    if (!bWasSuccessful)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Online session update failed : %s"), *InSessionName.ToString());
    }
}

void AROPGameSession::HandleLobbyPhaseChanged(EROPLobbyPhase NewPhase, EROPLobbyPhase OldPhase)
{
    RequestSessionAdvertisementRefresh();
}
