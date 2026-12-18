// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGMInGame.h"
#include <Kismet/GameplayStatics.h>
#include <GameFramework/PlayerController.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <Game/Session/ROPGameSession.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Player/State/ROPPlayerState.h>
#include <Data/Coop/ROPCoopRules.h>
#include <Data/Coop/ROPCoopSettings.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <GameFramework/Pawn.h>
#include <GlobalDefines/ROPGameplayTags.h>

#if WITH_EDITOR
#include <Settings/LevelEditorPlaySettings.h>
#if WITH_EDITOR
#include <Editor.h>
#endif
#endif

#define LOCTEXT_NAMESPACE "ROPGMInGame"

AROPGMInGame::AROPGMInGame()
{
    GameStateClass = AROPGSInGame::StaticClass();
    GameSessionClass = AROPGameSession::StaticClass();
}

bool AROPGMInGame::IsAcceptingNewPlayers() const
{
    if (!GetInGameGameState())
    {
        /* 설정 실수(GameStateClass가 AROPGSInGame이 아님) → 진행 상태를 알 수 없으므로 거부 */
        ROP_LOG(LogROPGame, Error, TEXT("InGame GameState missing (GameStateClass[%s] is not AROPGSInGame). Rejecting login."), *GetNameSafe(GameStateClass));
        return false;
    }

    /* 인게임 맵은 로비에서 seamless 이동으로만 들어온다(이동은 로그인을 거치지 않음). 새 접속은 받지 않는다. */
#if WITH_EDITOR
    /* 예외: PIE로 인게임 맵을 바로 켠 시험에서는 입장 대기 동안만 받는다. */
    const UWorld* World = GetWorld();
    if (World && World->IsPlayInEditor())
    {
        const EROPInGamePhase Phase = GetInGamePhase();
        return Phase == EROPInGamePhase::None || Phase == EROPInGamePhase::WaitingPlayers;
    }
#endif

    return false;
}

void AROPGMInGame::SetInGamePhase(EROPInGamePhase NewPhase)
{
    if (AROPGSInGame* InGameGS = GetInGameGameState())
    {
        InGameGS->SetInGamePhase(NewPhase);
    }
}

EROPInGamePhase AROPGMInGame::GetInGamePhase() const
{
    const AROPGSInGame* InGameGS = GetInGameGameState();
    return InGameGS ? InGameGS->GetInGamePhase() : EROPInGamePhase::None;
}

bool AROPGMInGame::ReturnToHotel(EROPInGamePhase ReasonPhase)
{
    const EROPInGamePhase Phase = GetInGamePhase();
    if (Phase == EROPInGamePhase::Wiped || 
        Phase == EROPInGamePhase::Cleared || 
        Phase == EROPInGamePhase::Aborted)
    {
        /* 이미 복귀 중 */
        return false;
    }

    if (HotelMap.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("HotelMap is not set."));
        return false;
    }

    GetWorldTimerManager().ClearTimer(ArrivalTimeoutHandle);
    ClearAllDownedCountdown();
    GetWorldTimerManager().ClearTimer(WipeReturnTimerHandle);
    GetWorldTimerManager().ClearTimer(ClearReturnTimerHandle);
    SetInGamePhase(ReasonPhase);

    return TravelToHotel();
}

bool AROPGMInGame::TravelToHotel()
{
    /* 월드가 내려가는 중(PIE 중지, 서버 종료)이면 이동하지 않는다.
       이동을 시작하면 맵 비동기 로드가 끝났을 때 이미 사라진 월드를 찾다가 크래시가 난다 (SeamlessTravelLoadCallback) */
    if (IsWorldTearingDown())
    {
        ROP_LOG(LogROPGame, Log, TEXT("ServerTravel skipped : world is tearing down"));
        return false;
    }

    if (HotelMap.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("HotelMap is not set."));
        return false;
    }

    const FString MapURL = HotelMap.ToSoftObjectPath().GetLongPackageName();
    ROP_LOG(LogROPGame, Log, TEXT("ServerTravel : %s"), *MapURL);

    return GetWorld()->ServerTravel(MapURL, false);
}

void AROPGMInGame::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);

    OptionExpectedPlayers = UGameplayStatics::GetIntOption(Options, TEXT("ExpectedPlayers"), 0);
}

void AROPGMInGame::InitGameState()
{
    Super::InitGameState();

    /* GameState BeginPlay(게이지를 최대치로 채움)보다 먼저 규칙을 정한다 */
    if (AROPGSInGame* InGameGS = GetInGameGameState())
    {
        InGameGS->SetCoopRules(SelectCoopRules());
    }

    BindWipeWatch();
}

void AROPGMInGame::StartPlay()
{
    Super::StartPlay();

    /* seamless로 들어왔는데 아직 아무도 로드를 끝내지 못했으면 여기서 대기를 시작한다. */
    BeginWaitingPlayers();
}

void AROPGMInGame::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    /* seamless 이동에서는 PostSeamlessTravel이 StartPlay보다 먼저 이걸 부를 수 있다. */
    BeginWaitingPlayers();

    const EROPInGamePhase Phase = GetInGamePhase();
    if (Phase == EROPInGamePhase::None)
    {
        /* 비정상: GameState가 없어 입장 대기를 시작하지 못함 → 엔진 기본(바로 스폰) */
        ROP_LOG(LogROPGame, Warning, TEXT("Waiting not started (no InGame GameState). Spawn immediately : %s"), *GetNameSafe(NewPlayer));
        Super::HandleStartingNewPlayer_Implementation(NewPlayer);
        return;
    }

    if (Phase != EROPInGamePhase::WaitingPlayers)
    {
        /* 입장 대기가 끝난 뒤의 도착은 정상 경로가 아니다(새 접속 거부, 늦은 인원은 시작 때 추방) → 추방 */
        ROP_LOG(LogROPGame, Warning, TEXT("Unexpected arrival after waiting : %s, Phase[%s]"),
            *GetNameSafe(NewPlayer), *UEnum::GetValueAsString(Phase));

        const bool bKicked = NewPlayer && GameSession
            && GameSession->KickPlayer(NewPlayer, NSLOCTEXT("ROPGMInGame", "LateArrival", "The expedition has already started."));

        if (!bKicked)
        {
            /* 로컬 컨트롤러(리슨 서버 호스트 등)는 추방할 수 없다 → 엔진 기본 */
            Super::HandleStartingNewPlayer_Implementation(NewPlayer);
        }
        return;
    }

    /* 대기 중: 스폰을 보류하고 도착만 기록 */
    if (NewPlayer)
    {
        ArrivedPlayers.AddUnique(NewPlayer);
    }

    ExpectedPlayerCount = FMath::Max(ExpectedPlayerCount, ArrivedPlayers.Num());

    ROP_LOG(LogROPGame, Log, TEXT("Player arrived : %s (%d / %d)"),
        *GetNameSafe(NewPlayer), ArrivedPlayers.Num(), ExpectedPlayerCount);

    UpdateArrivalCount();
    TryStartExpedition();
}

void AROPGMInGame::Logout(AController* Exiting)
{
    APlayerController* ExitingPC = Cast<APlayerController>(Exiting);
    if (ExitingPC && GetInGamePhase() == EROPInGamePhase::WaitingPlayers)
    {
        /* 도착했든 아직 로딩 중이었든 기대 인원에서 뺀다. */
        ArrivedPlayers.Remove(ExitingPC);
        ExpectedPlayerCount = FMath::Max(ExpectedPlayerCount - 1, ArrivedPlayers.Num());

        ROP_LOG(LogROPGame, Log, TEXT("Player left while waiting : %s (%d / %d)"),
            *GetNameSafe(ExitingPC), ArrivedPlayers.Num(), ExpectedPlayerCount);

        Super::Logout(Exiting);

        UpdateArrivalCount();
        TryStartExpedition();
        return;
    }

    Super::Logout(Exiting);

    /* 마지막 플레이어가 나갔다. GetNumPlayers는 아직 월드에 남아 있는 나가는 컨트롤러까지 세므로 직접 센다 */
    if (ExitingPC && CountRemainingPlayers(ExitingPC) == 0)
    {
        HandleAllPlayersLeft();
        return;
    }

    /* 남은 인원이 모두 쓰러져 있으면 전멸 (나간 사람의 PlayerState 정리가 끝난 뒤 검사) */
    EvaluateWipeNextTick();
}

int32 AROPGMInGame::CountRemainingPlayers(const AController* Excluding) const
{
    int32 Count = 0;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        const APlayerController* PC = It->Get();
        if (PC && PC != Excluding && !IsSwappedOutPlayerController(PC))
        {
            ++Count;
        }
    }
    return Count;
}

bool AROPGMInGame::IsWorldTearingDown() const
{
    const UWorld* World = GetWorld();
    if (!World || World->bIsTearingDown || IsEngineExitRequested())
    {
        return true;
    }

#if WITH_EDITOR
    /* PIE 종료 : 에디터는 bIsTearingDown을 켜기 전에 로컬 플레이어부터 로그아웃시킨다.
       이때 호텔로 ServerTravel하면 PIE 월드가 사라진 뒤 로딩 콜백에서 에디터가 죽는다 (HandleInvalidWorldContext) */
    if (World->WorldType == EWorldType::PIE && GEditor && GEditor->ShouldEndPlayMap())
    {
        return true;
    }
#endif

    return false;
}

void AROPGMInGame::HandleAllPlayersLeft()
{
    const EROPInGamePhase Phase = GetInGamePhase();
    if (Phase == EROPInGamePhase::None || Phase == EROPInGamePhase::WaitingPlayers)
    {
        /* 입장 대기 중에는 도착 제한 시간이 처리한다 */
        return;
    }

    /* 월드가 내려가면서 접속이 끊긴 것(PIE 중지, 서버 종료)은 플레이어가 나간 것이 아니다 */
    if (IsWorldTearingDown())
    {
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("All players left : Phase[%s] -> return to hotel"), *UEnum::GetValueAsString(Phase));

    /* 전멸·클리어·중단으로 이미 복귀 중이면 ReturnToHotel이 아무것도 하지 않는다 (예약된 복귀 타이머가 그대로 이동) */
    if (!ReturnToHotel(EROPInGamePhase::Aborted))
    {
        ROP_LOG(LogROPGame, Log, TEXT("All players left : already returning or hotel map not set"));
    }
}

AROPGSInGame* AROPGMInGame::GetInGameGameState() const
{
    return GetGameState<AROPGSInGame>();
}

void AROPGMInGame::BeginWaitingPlayers()
{
    /* 단계는 None에서 한 번 벗어나면 돌아오지 않으므로 한 번만 실행된다. */
    if (!GetInGameGameState() || GetInGamePhase() != EROPInGamePhase::None)
    {
        return;
    }

    ExpectedPlayerCount = ResolveExpectedPlayerCount();

    SetInGamePhase(EROPInGamePhase::WaitingPlayers);
    UpdateArrivalCount();

    GetWorldTimerManager().SetTimer(ArrivalTimeoutHandle, this, &AROPGMInGame::OnArrivalTimeout, ArrivalTimeout, false);

    ROP_LOG(LogROPGame, Log, TEXT("Waiting players : Expected[%d], Timeout[%.1f]"), ExpectedPlayerCount, ArrivalTimeout);
}

int32 AROPGMInGame::ResolveExpectedPlayerCount() const
{
    if (OptionExpectedPlayers > 0)
    {
        return OptionExpectedPlayers;
    }

    UWorld* World = GetWorld();

    /*
     * seamless: 이전 맵에서 넘어온 컨트롤러(로딩 중인 것 포함)가 이미 이 월드에 있다.
     * IsInSeamlessTravel()로 거르면 안 된다 : 엔진은 전환 플래그를 끈 뒤에 PostSeamlessTravel을 부르므로(World.cpp)
     * 여기 도착할 때는 이미 false다 → 기대 인원이 GameSession 최대 인원(3)으로 잡혀 60초를 기다렸다.
     * seamless가 아닌 시작(PIE 직접 실행 등)은 StartPlay 시점에 컨트롤러가 0개라 아래 경로로 넘어간다.
     */
    if (World)
    {
        int32 Count = 0;
        for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
        {
            if (It->IsValid() && !IsSwappedOutPlayerController(It->Get()))
            {
                ++Count;
            }
        }

        if (Count > 0)
        {
            return Count;
        }
    }

#if WITH_EDITOR
    if (World && World->IsPlayInEditor())
    {
        int32 NumPIEClients = 0;
        if (GetDefault<ULevelEditorPlaySettings>()->GetPlayNumberOfClients(NumPIEClients) && NumPIEClients > 0)
        {
            return NumPIEClients;
        }
    }
#endif

    return GameSession ? FMath::Max(GameSession->MaxPlayers, 1) : 1;
}

void AROPGMInGame::UpdateArrivalCount()
{
    ArrivedPlayers.RemoveAll([](const TWeakObjectPtr<APlayerController>& PC) { return !PC.IsValid(); });

    if (AROPGSInGame* InGameGS = GetInGameGameState())
    {
        InGameGS->SetArrivalCount(ArrivedPlayers.Num(), ExpectedPlayerCount);
    }
}

void AROPGMInGame::TryStartExpedition()
{
    if (GetInGamePhase() != EROPInGamePhase::WaitingPlayers || ArrivedPlayers.IsEmpty())
    {
        return;
    }

    if (ArrivedPlayers.Num() >= ExpectedPlayerCount)
    {
        StartExpedition();
    }
}

void AROPGMInGame::OnArrivalTimeout()
{
    if (GetInGamePhase() != EROPInGamePhase::WaitingPlayers)
    {
        return;
    }

    ROP_LOG(LogROPGame, Warning, TEXT("Arrival timeout : %d / %d"), ArrivedPlayers.Num(), ExpectedPlayerCount);

    if (ArrivedPlayers.IsEmpty())
    {
        /* 아무도 로드를 끝내지 못함(모두 로딩 중이거나 모두 나감) → 원정 실패, 호텔로 */
        if (!ReturnToHotel(EROPInGamePhase::Aborted))
        {
            ROP_LOG(LogROPGame, Error, TEXT("Abort failed : could not return to hotel."));
        }
        return;
    }

    StartExpedition();
}

void AROPGMInGame::StartExpedition()
{
    GetWorldTimerManager().ClearTimer(ArrivalTimeoutHandle);

    /* 단계를 먼저 바꿔 추방에 따른 Logout이 대기 인원 계산을 건드리지 않게 한다. */
    SetInGamePhase(EROPInGamePhase::Exploring);

    /* 아직 로딩 중인 인원 추방 */
    TArray<APlayerController*> LatePlayers;
    for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PC = It->Get();
        if (PC && !IsSwappedOutPlayerController(PC) && !ArrivedPlayers.Contains(PC))
        {
            LatePlayers.Add(PC);
        }
    }

    for (APlayerController* PC : LatePlayers)
    {
        if (GameSession)
        {
            GameSession->KickPlayer(PC, LOCTEXT("ArrivalTimeout", "Failed to load the expedition in time."));
        }
    }

    ROP_LOG(LogROPGame, Log, TEXT("Expedition start : Players[%d], Kicked[%d]"), ArrivedPlayers.Num(), LatePlayers.Num());

    /* 도착한 인원 한꺼번에 스폰 */
    const TArray<TWeakObjectPtr<APlayerController>> PlayersToStart = ArrivedPlayers;
    ArrivedPlayers.Reset();

    for (const TWeakObjectPtr<APlayerController>& PC : PlayersToStart)
    {
        if (PC.IsValid())
        {
            SpawnArrivedPlayer(PC.Get());
        }
    }
}

void AROPGMInGame::SpawnArrivedPlayer(APlayerController* PC)
{
    if (!PC)
    {
        return;
    }

    /* 엔진 기본 입장 처리와 같은 조건(관전자 시작·관전 강제·리스폰 가능) */
    if (!bStartPlayersAsSpectators && !MustSpectate(PC) && PlayerCanRestart(PC))
    {
        RestartPlayer(PC);
    }
}

#pragma region [Coop Rules]
const UROPCoopRules* AROPGMInGame::SelectCoopRules() const
{
    /* 난이도가 생기면 OptionsString(?Difficulty=)으로 규칙 에셋을 고른다 */
    return UROPCoopSettings::GetDefaultCoopRules();
}
#pragma endregion

#pragma region [Wipe]
void AROPGMInGame::BindWipeWatch()
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS)
    {
        return;
    }

    InGameGS->OnPlayerStateAdded.AddUObject(this, &ThisClass::OnWatchedPlayerStateAdded);
    InGameGS->OnPlayerStateRemoved.AddUObject(this, &ThisClass::OnWatchedPlayerStateRemoved);

    /* 이미 들어와 있는 PlayerState의 생존상태 변경에 대한 이벤트 바인딩 */
    for (APlayerState* PlayerState : InGameGS->PlayerArray)
    {
        WatchPlayerLifeState(PlayerState);
    }
}

void AROPGMInGame::WatchPlayerLifeState(APlayerState* PlayerState)
{
    AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(PlayerState);
    if (ROPPlayerState && !ROPPlayerState->OnLifeStateChanged.IsBoundToObject(this))
    {
        ROPPlayerState->OnLifeStateChanged.AddUObject(this, &ThisClass::OnWatchedPlayerLifeStateChanged);
    }
}

void AROPGMInGame::OnWatchedPlayerStateAdded(APlayerState* PlayerState)
{
    WatchPlayerLifeState(PlayerState);
    EvaluateWipe();
}

void AROPGMInGame::OnWatchedPlayerStateRemoved(APlayerState* PlayerState)
{
    EvaluateWipeNextTick();
}

void AROPGMInGame::OnWatchedPlayerLifeStateChanged(AROPPlayerState* PlayerState, EROPPlayerLifeState NewState, EROPPlayerLifeState OldState)
{
    /* 클리어 중에 쓰러지면 바로 일으킨다 (기절 Ability가 시작되는 도중이므로 다음 틱에) */
    if (NewState == EROPPlayerLifeState::Downed && GetInGamePhase() == EROPInGamePhase::Cleared)
    {
        TWeakObjectPtr<AROPPlayerState> WeakPlayerState = PlayerState;
        GetWorldTimerManager().SetTimerForNextTick([this, WeakPlayerState]()
        {
            RevivePlayer(WeakPlayerState.Get());
        });
        return;
    }

    EvaluateWipe();
}

void AROPGMInGame::EvaluateWipeNextTick()
{
    GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::EvaluateWipe);
}

void AROPGMInGame::EvaluateWipe()
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !InGameGS->IsRevivePhase())
    {
        /* 입장 대기·전멸·클리어 등 : 판정하지 않는다 (탐험·보스전만) */
        ClearAllDownedCountdown();
        return;
    }

    /* 접속 중인 플레이어 (나간 사람·관전자는 뺀다) */
    int32 NumPlayers = 0;
    int32 NumAlive = 0;
    for (const APlayerState* PlayerState : InGameGS->PlayerArray)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(PlayerState);
        if (!ROPPlayerState || ROPPlayerState->IsInactive() || ROPPlayerState->IsOnlyASpectator())
        {
            continue;
        }

        ++NumPlayers;
        if (ROPPlayerState->GetLifeState() == EROPPlayerLifeState::Alive)
        {
            ++NumAlive;
        }
    }

    if (NumPlayers == 0 || NumAlive > 0)
    {
        /* 아무도 없거나(전원 나감은 전멸로 보지 않는다) 누군가 살아 있음 */
        ClearAllDownedCountdown();
        return;
    }

    /* 전원 쓰러짐 */
    const UROPCoopRules* Rules = InGameGS->GetCoopRules();
    if (!InGameGS->CanAffordRevive(Rules->SelfReviveCost))
    {
        ROP_LOG(LogROPGame, Log, TEXT("Wipe : all %d players down, revive gauge %d < self revive cost %d"),
            NumPlayers, InGameGS->GetReviveGauge(), Rules->SelfReviveCost);
        BeginWipe();
        return;
    }

    /* 게이지가 남아 있음 → 제한 시간 동안 누군가 스스로 일어나길 기다린다 */
    if (Rules->AllDownedWipeTime > 0.f && !GetWorldTimerManager().IsTimerActive(AllDownedTimerHandle))
    {
        GetWorldTimerManager().SetTimer(AllDownedTimerHandle, this, &ThisClass::OnAllDownedTimeout, Rules->AllDownedWipeTime, false);
        InGameGS->SetAllDownedDeadline(InGameGS->GetServerWorldTimeSeconds() + Rules->AllDownedWipeTime);

        ROP_LOG(LogROPGame, Log, TEXT("All %d players down : wipe in %.1fs unless someone revives (gauge %d)"),
            NumPlayers, Rules->AllDownedWipeTime, InGameGS->GetReviveGauge());
    }
}

void AROPGMInGame::ClearAllDownedCountdown()
{
    if (GetWorldTimerManager().IsTimerActive(AllDownedTimerHandle))
    {
        ROP_LOG(LogROPGame, Log, TEXT("All downed countdown cleared"));
    }
    GetWorldTimerManager().ClearTimer(AllDownedTimerHandle);

    if (AROPGSInGame* InGameGS = GetInGameGameState())
    {
        InGameGS->SetAllDownedDeadline(0.0);
    }
}

void AROPGMInGame::OnAllDownedTimeout()
{
    ROP_LOG(LogROPGame, Log, TEXT("Wipe : all downed time limit reached"));
    BeginWipe();
}

void AROPGMInGame::BeginWipe()
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !InGameGS->IsRevivePhase())
    {
        return;
    }

    ClearAllDownedCountdown();

    /* 단계가 바뀌면 소생이 막히고 클라이언트가 사망 화면을 띄운다 */
    SetInGamePhase(EROPInGamePhase::Wiped);

    const float ReturnDelay = InGameGS->GetCoopRules()->WipeReturnDelay;
    ROP_LOG(LogROPGame, Log, TEXT("Wipe : returning to hotel in %.1fs"), ReturnDelay);

    if (ReturnDelay > 0.f)
    {
        GetWorldTimerManager().SetTimer(WipeReturnTimerHandle, this, &ThisClass::OnWipeReturnTimer, ReturnDelay, false);
    }
    else
    {
        OnWipeReturnTimer();
    }
}

void AROPGMInGame::OnWipeReturnTimer()
{
    if (!TravelToHotel())
    {
        ROP_LOG(LogROPGame, Error, TEXT("Wipe : could not return to hotel."));
    }
}
#pragma endregion

#pragma region [Clear]
void AROPGMInGame::NotifyBossDefeated()
{
    ROP_LOG(LogROPGame, Log, TEXT("Boss defeated"));
    BeginClear();
}

void AROPGMInGame::BeginClear()
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !InGameGS->IsRevivePhase())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Clear : not exploring or boss fight (Phase[%s])"), *UEnum::GetValueAsString(GetInGamePhase()));
        return;
    }

    ClearAllDownedCountdown();

    /* 단계를 먼저 바꾼다 (클라이언트가 귀환 카운트다운을 띄우고, 이후 쓰러지는 플레이어도 자동으로 일으킨다) */
    SetInGamePhase(EROPInGamePhase::Cleared);

    ReviveAllDownedPlayers();

    const float ReturnDelay = InGameGS->GetCoopRules()->ClearReturnDelay;
    ROP_LOG(LogROPGame, Log, TEXT("Clear : returning to hotel in %.1fs"), ReturnDelay);

    if (ReturnDelay > 0.f)
    {
        GetWorldTimerManager().SetTimer(ClearReturnTimerHandle, this, &ThisClass::OnClearReturnTimer, ReturnDelay, false);
    }
    else
    {
        OnClearReturnTimer();
    }
}

void AROPGMInGame::ReviveAllDownedPlayers()
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS)
    {
        return;
    }

    for (APlayerState* PlayerState : InGameGS->PlayerArray)
    {
        AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(PlayerState);
        if (ROPPlayerState && ROPPlayerState->GetLifeState() == EROPPlayerLifeState::Downed)
        {
            RevivePlayer(ROPPlayerState);
        }
    }
}

void AROPGMInGame::RevivePlayer(AROPPlayerState* PlayerState)
{
    APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
    if (!Pawn || PlayerState->GetLifeState() != EROPPlayerLifeState::Downed)
    {
        return;
    }

    /* 동료가 살려 줄 때와 같은 이벤트 (소생되는 쪽 Ability가 기절 취소·체력 회복·일어나기). 게이지는 쓰지 않는다 */
    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_Character_Revive;
    EventData.Instigator = Pawn;
    EventData.Target = Pawn;
    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Pawn, ROPGameplayTags::Event_Character_Revive, EventData);

    ROP_LOG(LogROPGame, Log, TEXT("Clear : revive downed player [%s]"), *PlayerState->GetPlayerName());
}

void AROPGMInGame::OnClearReturnTimer()
{
    if (!TravelToHotel())
    {
        ROP_LOG(LogROPGame, Error, TEXT("Clear : could not return to hotel."));
    }
}
#pragma endregion

#pragma region [Test Commands]
void AROPGMInGame::ROPForceStart()
{
#if !UE_BUILD_SHIPPING
    if (GetInGamePhase() != EROPInGamePhase::WaitingPlayers)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ROPForceStart : not waiting (Phase[%s])"), *UEnum::GetValueAsString(GetInGamePhase()));
        return;
    }

    if (ArrivedPlayers.IsEmpty())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ROPForceStart : no arrived player yet (0 / %d)"), ExpectedPlayerCount);
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("ROPForceStart : %d / %d"), ArrivedPlayers.Num(), ExpectedPlayerCount);
    StartExpedition();
#endif
}

void AROPGMInGame::ROPSetPhase(const FString& PhaseName)
{
#if !UE_BUILD_SHIPPING
    EROPInGamePhase NewPhase;
    if (!ParseInGamePhase(PhaseName, NewPhase))
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ROPSetPhase : unknown phase [%s] (WaitingPlayers / Exploring / BossFight / Wiped / Cleared / Aborted)"), *PhaseName);
        return;
    }

    /* 클리어는 자동 부활·귀환 타이머까지 같이 (단계만 바꾸면 호텔로 가지 않는다) */
    if (NewPhase == EROPInGamePhase::Cleared)
    {
        NotifyBossDefeated();
        return;
    }

    SetInGamePhase(NewPhase);
#endif
}

void AROPGMInGame::ROPReturnToHotel(const FString& ReasonPhaseName)
{
#if !UE_BUILD_SHIPPING
    EROPInGamePhase ReasonPhase = EROPInGamePhase::Wiped;
    if (!ReasonPhaseName.IsEmpty() && !ParseInGamePhase(ReasonPhaseName, ReasonPhase))
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ROPReturnToHotel : unknown phase [%s] (Wiped / Cleared / Aborted)"), *ReasonPhaseName);
        return;
    }

    const bool bTraveling = ReturnToHotel(ReasonPhase);
    ROP_LOG(LogROPGame, Log, TEXT("ROPReturnToHotel : %s"), bTraveling ? TEXT("traveling") : TEXT("failed (already returning or HotelMap not set)"));
#endif
}

void AROPGMInGame::ROPForceWipe()
{
#if !UE_BUILD_SHIPPING
    const AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !InGameGS->IsRevivePhase())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ROPForceWipe : not exploring or boss fight (Phase[%s])"), *UEnum::GetValueAsString(GetInGamePhase()));
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("ROPForceWipe"));
    BeginWipe();
#endif
}

void AROPGMInGame::ROPForceClear()
{
#if !UE_BUILD_SHIPPING
    ROP_LOG(LogROPGame, Log, TEXT("ROPForceClear"));
    NotifyBossDefeated();
#endif
}

bool AROPGMInGame::ParseInGamePhase(const FString& PhaseName, EROPInGamePhase& OutPhase)
{
    const UEnum* PhaseEnum = StaticEnum<EROPInGamePhase>();
    const FString Trimmed = PhaseName.TrimStartAndEnd();

    /* 마지막 항목은 _MAX라 제외 */
    for (int32 Index = 0; Index < PhaseEnum->NumEnums() - 1; ++Index)
    {
        if (PhaseEnum->GetNameStringByIndex(Index).Equals(Trimmed, ESearchCase::IgnoreCase))
        {
            OutPhase = static_cast<EROPInGamePhase>(PhaseEnum->GetValueByIndex(Index));
            return true;
        }
    }
    return false;
}
#pragma endregion

#undef LOCTEXT_NAMESPACE
