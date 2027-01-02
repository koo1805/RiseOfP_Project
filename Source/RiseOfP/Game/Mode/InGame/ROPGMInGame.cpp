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
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameFramework/Pawn.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <LevelObject/BossGate/ROPBossGate.h>
#include <Game/Components/ROPBossEncounterComponent.h>
#include <Spawner/ROPEnemySpawner.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Character/ROPCharacterBase.h>
#include <Components/CapsuleComponent.h>
#include <Components/SceneComponent.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <GameFramework/PlayerState.h>
#include <EngineUtils.h>
#include <TimerManager.h>
#include <Engine/PlayerStartPIE.h>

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

    BossEncounterComponent = CreateDefaultSubobject<UROPBossEncounterComponent>(TEXT("BossEncounterComponent"));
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
        /* 보스전이 끝나는 단계(전멸·클리어·중단)로 가면 진행 중이던 보스 페이즈 전환도 그만둔다
           (전멸 화면 위로 암전이 걸리거나, 끝난 판에 다음 보스가 나오지 않게) */
        if (NewPhase != EROPInGamePhase::Exploring && NewPhase != EROPInGamePhase::BossFight)
        {
            BossEncounterComponent->CancelPhaseTransition();
        }

        InGameGS->SetInGamePhase(NewPhase);

        /* 탐험이 끝나면(보스전·전멸·클리어 등) 진행 중이던 보스방 입장 내용도 비운다 (막이 열린 채 남지 않게).
           단계를 바꾼 뒤에 비운다 : 먼저 비우면 "입장도 아니고 보스전도 아닌" 순간이 생겨 보스 체력바가 깜빡이고 보스 음악이 다시 시작된다 */
        if (NewPhase != EROPInGamePhase::Exploring && InGameGS->GetBossEntry().IsValid())
        {
            InGameGS->ClearBossEntry();
        }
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
        Phase == EROPInGamePhase::Returning ||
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
    GetWorldTimerManager().ClearTimer(ClearCelebrateTimerHandle);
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

    BindBossGates();
    BindEnemySpawners();

    /* 마지막 페이즈 보스까지 죽으면 클리어 */
    BossEncounterComponent->OnAllBossesDefeated.AddUObject(this, &ThisClass::NotifyBossDefeated);
    BossEncounterComponent->OnPhaseSwapping.AddUObject(this, &ThisClass::HandleBossPhaseSwapping);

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
            && GameSession->KickPlayer(NewPlayer, NSLOCTEXT("ROPGMInGame", "LateArrival", "탐험이 이미 시작되어\n참가할 수 없습니다."));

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

    /* 막에 상호작용한 플레이어가 나가면 진행 중이던 보스방 입장을 취소한다 (PlayerState는 Super::Logout 뒤에는 쓸 수 없다) */
    if (const AROPGSInGame* InGameGS = GetInGameGameState())
    {
        const FROPBossEntry& BossEntry = InGameGS->GetBossEntry();
        if (BossEntry.IsValid() && Exiting && BossEntry.Initiator == Exiting->PlayerState)
        {
            ROP_LOG(LogROPGame, Log, TEXT("Boss entry : initiator left"));
            EndBossEntry(true);
        }
        else if (BossEntry.IsValid() && Exiting && BossEntryParticipants.Remove(TWeakObjectPtr<APlayerState>(Exiting->PlayerState.Get())) > 0)
        {
            /* 기다리던 플레이어가 나갔다 → 그 사람은 기다리지 않는다 */
            ROP_LOG(LogROPGame, Log, TEXT("Boss entry : follower left"));
            TryFinishBossEntry();
        }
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
            GameSession->KickPlayer(PC, LOCTEXT("ArrivalTimeout", "제한 시간 안에 이동을 마치지 못해\n접속이 종료되었습니다."));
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
    if (bStartPlayersAsSpectators || MustSpectate(PC) || !PlayerCanRestart(PC))
    {
        return;
    }

#if WITH_EDITOR
    /* 에디터의 "여기서 플레이" : 모든 플레이어의 시작 지점이 클릭한 한 점(APlayerStartPIE)이 된다.
       여러 명을 같은 점에 한꺼번에 스폰하면 겹쳐서 스폰에 실패하거나(로딩 화면에서 멈춤) 머신마다 다르게 밀려난다
       → 먼저 스폰된 인원 수만큼 옆으로 벌려 세운다 (0, +1, -1, +2, -2 … 칸). 맵에 놓인 시작 지점을 쓰는 정식 흐름은 그대로 */
    if (const AActor* StartSpot = FindPlayerStart(PC); StartSpot && StartSpot->IsA<APlayerStartPIE>())
    {
        int32 SpawnedCount = 0;
        for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
        {
            const APlayerController* OtherPC = It->Get();
            if (OtherPC && OtherPC != PC && OtherPC->GetPawn())
            {
                ++SpawnedCount;
            }
        }

        const float SlotSpacing = 120.f;
        const int32 Slot = (SpawnedCount + 1) / 2;
        const float Side = (SpawnedCount % 2 == 1) ? 1.f : -1.f;

        const FRotator StartRotation(0.f, StartSpot->GetActorRotation().Yaw, 0.f);
        const FVector StartLocation = StartSpot->GetActorLocation() + StartRotation.RotateVector(FVector::RightVector) * (Slot * SlotSpacing * Side);

        RestartPlayerAtTransform(PC, FTransform(StartRotation, StartLocation));
        return;
    }
#endif

    RestartPlayer(PC);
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
    /* 클리어 뒤(여유 구간·귀환 카운트다운)에 쓰러지면 바로 일으킨다 (기절 Ability가 시작되는 도중이므로 다음 틱에) */
    const EROPInGamePhase CurrentPhase = GetInGamePhase();
    if (NewState == EROPPlayerLifeState::Downed && (CurrentPhase == EROPInGamePhase::Cleared || CurrentPhase == EROPInGamePhase::Returning))
    {
        TWeakObjectPtr<AROPPlayerState> WeakPlayerState = PlayerState;
        GetWorldTimerManager().SetTimerForNextTick([this, WeakPlayerState]()
        {
            RevivePlayer(WeakPlayerState.Get());
        });
        return;
    }

    /* 보스전 중에 플레이어가 쓰러졌다 → 보스가 한마디 할 수 있다 */
    if (NewState == EROPPlayerLifeState::Downed && CurrentPhase == EROPInGamePhase::BossFight)
    {
        BossEncounterComponent->NotifyMonologueEvent(EROPBossMonologueEvent::PlayerDowned);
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

    /* 단계를 먼저 바꾼다 (클라이언트가 처치 알림을 띄우고, 이후 쓰러지는 플레이어도 자동으로 일으킨다) */
    SetInGamePhase(EROPInGamePhase::Cleared);

    ReviveAllDownedPlayers();

    /* 여유 구간 : 귀환 카운트다운은 이 시간이 지난 뒤에 시작한다 */
    const float CelebrateTime = InGameGS->GetCoopRules()->ClearCelebrateTime;
    ROP_LOG(LogROPGame, Log, TEXT("Clear : return countdown starts in %.1fs"), CelebrateTime);

    if (CelebrateTime > 0.f)
    {
        GetWorldTimerManager().SetTimer(ClearCelebrateTimerHandle, this, &ThisClass::BeginClearReturn, CelebrateTime, false);
    }
    else
    {
        BeginClearReturn();
    }
}

void AROPGMInGame::BeginClearReturn()
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || InGameGS->GetInGamePhase() != EROPInGamePhase::Cleared)
    {
        return;
    }

    /* 단계가 바뀌면 클라이언트가 귀환 카운트다운을 띄운다 (마감 = 이 단계 시작 시각 + ClearReturnDelay) */
    SetInGamePhase(EROPInGamePhase::Returning);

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
    if (DepartureMotionTime <= 0.f || GetNumPlayers() == 0)
    {
        OnClearDepartureFinished();
        return;
    }

    /* 이동하지 못하면 사라진 캐릭터는 출발 Ability가 스스로 되돌린다 */
    StartTravelDeparture();
    GetWorldTimerManager().SetTimer(ClearReturnTimerHandle, this, &ThisClass::OnClearDepartureFinished, DepartureMotionTime, false);
}

void AROPGMInGame::OnClearDepartureFinished()
{
    if (!TravelToHotel())
    {
        ROP_LOG(LogROPGame, Error, TEXT("Clear : could not return to hotel."));
    }
}
#pragma endregion

#pragma region [Spawner Reward]
void AROPGMInGame::BindEnemySpawners()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    int32 NumSpawners = 0;
    for (TActorIterator<AROPEnemySpawner> It(World); It; ++It)
    {
        It->OnAllEnemiesDead.AddUObject(this, &ThisClass::HandleSpawnerEnemiesDead);
        ++NumSpawners;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Enemy spawners bound : %d"), NumSpawners);
}

void AROPGMInGame::HandleSpawnerEnemiesDead(AROPEnemySpawner* Spawner)
{
    if (!Spawner || Spawner->GetClearRewards().IsEmpty())
    {
        return;
    }

    const EROPInGamePhase Phase = GetInGamePhase();
    if (Phase != EROPInGamePhase::Exploring && Phase != EROPInGamePhase::BossFight)
    {
        ROP_LOG(LogROPGame, Log, TEXT("Spawner reward skipped : Spawner[%s] Phase[%s]"),
            *GetNameSafe(Spawner), *UEnum::GetValueAsString(Phase));
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Spawner reward granted : Spawner[%s] Items[%d]"),
        *GetNameSafe(Spawner), Spawner->GetClearRewards().Num());
    RechargeAllPlayers(Spawner->GetClearRewards());
}

void AROPGMInGame::RechargeAllPlayers(const TArray<FROPDropItem>& Items)
{
    if (!GameState)
    {
        return;
    }

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        const AROPPlayerState* ROPPlayerState = Cast<AROPPlayerState>(PlayerState);
        if (!ROPPlayerState || ROPPlayerState->IsInactive() || ROPPlayerState->IsOnlyASpectator())
        {
            continue;
        }

        UROPInventoryManagerComponent* InventoryManagerComponent = ROPPlayerState->GetInventoryManagerComponent();
        if (!InventoryManagerComponent)
        {
            continue;
        }

        /* GrantItems와 달리 획득 알림을 보내지 않는다 (퀵슬롯 수량은 인벤토리 복제로 바뀐다) */
        int32 AddedCount = 0;
        for (const FROPDropItem& Item : Items)
        {
            AddedCount += InventoryManagerComponent->AddItem(Item.ItemId, Item.Quantity);
        }

        ROP_LOG(LogROPGame, Log, TEXT("Recharge : Player[%s] Added[%d]"), *GetNameSafe(ROPPlayerState), AddedCount);

        /* 이미 가득 차서 늘어난 것이 없으면 연출도 없다 */
        UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(ROPPlayerState);
        if (AddedCount > 0 && ASC)
        {
            ASC->ExecuteGameplayCue(ROPGameplayTags::GameplayCue_Item_Recharge, FGameplayCueParameters());
        }
    }
}
#pragma endregion

#pragma region [Boss Entry]
void AROPGMInGame::BindBossGates()
{
    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    int32 NumGates = 0;
    for (TActorIterator<AROPBossGate> It(World); It; ++It)
    {
        It->OnInteracted.AddUObject(this, &ThisClass::HandleBossGateInteracted);
        It->OnEntryStageReached.AddUObject(this, &ThisClass::HandleBossGateEntryStageReached);
        It->OnEntryFinished.AddUObject(this, &ThisClass::HandleBossGateEntryFinished);
        ++NumGates;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Boss gates bound : %d"), NumGates);
}

void AROPGMInGame::HandleBossGateInteracted(AROPBossGate* Gate, AController* Interactor)
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    APlayerState* InteractorState = Interactor ? Interactor->PlayerState.Get() : nullptr;
    if (!InGameGS || !Gate || !InteractorState)
    {
        return;
    }

    /* 클라이언트가 본 안내와 달라졌을 수 있다 → 서버 기준으로 다시 확인한다 */
    const EROPBossGateEntryCheck Check = Gate->CheckEntry();
    if (Check != EROPBossGateEntryCheck::Ready)
    {
        ROP_LOG(LogROPGame, Log, TEXT("Boss entry refused : Gate[%s] Player[%s] Reason[%s]"),
            *GetNameSafe(Gate), *InteractorState->GetPlayerName(), AROPBossGate::EntryCheckToString(Check));
        return;
    }

    FROPBossEntry NewEntry;
    NewEntry.Gate = Gate;
    NewEntry.Initiator = InteractorState;
    InGameGS->SetBossEntry(NewEntry);
    BossFightGate = Gate;

    ROP_LOG(LogROPGame, Log, TEXT("Boss entry started : Gate[%s] Player[%s]"), *GetNameSafe(Gate), *InteractorState->GetPlayerName());

    /* 보스를 미리 세워 둔다 (등장 동작의 대기 구간에서 기다린다). 입장이 취소되면 EndBossEntry에서 없앤다 */
    BossEncounterComponent->SpawnBoss();

    /* 전원에게 입장 동작을 시킨다 (서버가 발동, 각자의 클라이언트도 실행).
       누른 플레이어 = 막을 걸어서 통과, 나머지 = 무릎 꿇고 기다리다 안쪽에서 등장 (OptionalObject2 = 등장할 자리 컴포넌트) */
    BossEntryParticipants.Reset();

    const TArray<USceneComponent*> AppearPoints = Gate->GetAppearPoints();
    int32 FollowerCount = 0;
    bool bWalkerStarted = false;
    for (APlayerState* PlayerState : InGameGS->PlayerArray)
    {
        if (!PlayerState || PlayerState->IsInactive() || PlayerState->IsOnlyASpectator())
        {
            continue;
        }

        APawn* Pawn = PlayerState->GetPawn();
        if (!Pawn)
        {
            continue;
        }

        const bool bWalker = PlayerState == InteractorState;

        FGameplayEventData EventData;
        EventData.EventTag = bWalker ? ROPGameplayTags::Event_Character_BossEntry_Walk : ROPGameplayTags::Event_Character_BossEntry_Follow;
        EventData.Instigator = Interactor->GetPawn();
        EventData.Target = Pawn;
        EventData.OptionalObject = Gate;
        if (!bWalker && !AppearPoints.IsEmpty())
        {
            /* 맵에 놓인 막의 컴포넌트라 클라이언트에서도 같은 것을 가리킨다 (자리가 모자라면 돌려 쓴다) */
            EventData.OptionalObject2 = AppearPoints[FollowerCount++ % AppearPoints.Num()];
        }
        UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Pawn, EventData.EventTag, EventData);

        /* 입장 동작 Ability는 이벤트를 받는 즉시 서버에서 발동한다. 발동한 플레이어만 참가자로 센다 (끝났다는 알림을 기다릴 대상) */
        const UAbilitySystemComponent* PlayerASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Pawn);
        if (PlayerASC && PlayerASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_BossEntry))
        {
            BossEntryParticipants.Add(TWeakObjectPtr<APlayerState>(PlayerState));
            bWalkerStarted |= bWalker;
        }
        else
        {
            ROP_LOG(LogROPGame, Warning, TEXT("Boss entry : entry ability did not start (Player[%s] %s)"),
                *PlayerState->GetPlayerName(), bWalker ? TEXT("walker") : TEXT("follower"));
        }
    }

    /* 통과하는 플레이어가 시작하지 못했으면 단계를 넘길 사람이 없다 → 취소 (기다리던 플레이어는 입장이 사라진 것을 보고 일어난다) */
    if (!bWalkerStarted)
    {
        EndBossEntry(true);
    }
}

void AROPGMInGame::HandleBossGateEntryStageReached(AROPBossGate* Gate, EROPBossEntryStage Stage)
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !Gate || InGameGS->GetBossEntry().Gate != Gate)
    {
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Boss entry stage : Gate[%s] Stage[%s]"), *GetNameSafe(Gate), *UEnum::GetValueAsString(Stage));

    InGameGS->SetBossEntryStage(Stage);

    /* 통과자가 안쪽에 도착했다 → 보스에게 쫓을 대상(접속한 전원의 캐릭터)을 알려 준다. 등장 대기 중이던 보스가 깨어난다 */
    if (Stage == EROPBossEntryStage::WalkerInside)
    {
        TArray<AROPCharacterBase*> Targets;
        for (APlayerState* PlayerState : InGameGS->PlayerArray)
        {
            if (!PlayerState || PlayerState->IsInactive() || PlayerState->IsOnlyASpectator())
            {
                continue;
            }

            if (AROPCharacterBase* PlayerCharacter = Cast<AROPCharacterBase>(PlayerState->GetPawn()))
            {
                Targets.Add(PlayerCharacter);
            }
        }

        BossEncounterComponent->EngageBoss(Targets);
    }
}

void AROPGMInGame::HandleBossGateEntryFinished(
AROPBossGate* Gate, AActor* Participant, bool bCancelled)
{
    const AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !Gate || InGameGS->GetBossEntry().Gate != Gate)
    {
        return;
    }

    const APawn* ParticipantPawn = Cast<APawn>(Participant);
    APlayerState* ParticipantState = ParticipantPawn ? ParticipantPawn->GetPlayerState() : nullptr;
    const bool bWalker = ParticipantState && ParticipantState == InGameGS->GetBossEntry().Initiator;

    BossEntryParticipants.Remove(TWeakObjectPtr<APlayerState>(ParticipantState));

    ROP_LOG(LogROPGame, Log, TEXT("Boss entry participant done : Player[%s] %s Result[%s] Remaining[%d]"),
        ParticipantState ? *ParticipantState->GetPlayerName() : TEXT("None"), bWalker ? TEXT("walker") : TEXT("follower"),
        bCancelled ? TEXT("cancelled") : TEXT("finished"), BossEntryParticipants.Num());

    /* 통과가 끊겼으면 입장 전체를 취소한다. 기다리던 플레이어가 끊긴 것은 그 사람만 빠진다 */
    if (bWalker && bCancelled)
    {
        EndBossEntry(true);
        return;
    }

    TryFinishBossEntry();
}

void AROPGMInGame::TryFinishBossEntry()
{
    /* 접속을 끊은 플레이어는 기다리지 않는다 */
    BossEntryParticipants.RemoveAll([](const TWeakObjectPtr<APlayerState>& PlayerState) { return !PlayerState.IsValid(); });

    if (BossEntryParticipants.IsEmpty())
    {
        EndBossEntry(false);
    }
}

void AROPGMInGame::EndBossEntry(bool bCancelled)
{
    AROPGSInGame* InGameGS = GetInGameGameState();
    if (!InGameGS || !InGameGS->GetBossEntry().IsValid())
    {
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Boss entry ended : Gate[%s] Result[%s]"), *GetNameSafe(InGameGS->GetBossEntry().Gate), bCancelled ? TEXT("cancelled") : TEXT("finished"));

    BossEntryParticipants.Reset();

    /* 전원의 입장 동작이 끝났다 → 보스전 (취소됐으면 탐험 그대로). 입장 내용은 단계를 바꾼 뒤에 비운다 (SetInGamePhase 주석 참고) */
    if (!bCancelled && GetInGamePhase() == EROPInGamePhase::Exploring)
    {
        SetInGamePhase(EROPInGamePhase::BossFight);
    }

    InGameGS->ClearBossEntry();

    /* 취소됐으면 미리 세워 둔 보스를 없앤다 */
    if (bCancelled)
    {
        BossEncounterComponent->DespawnBoss();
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
        ROP_LOG(LogROPGame, Warning, TEXT("ROPSetPhase : unknown phase [%s] (WaitingPlayers / Exploring / BossFight / Wiped / Cleared / Returning / Aborted)"), *PhaseName);
        return;
    }

    /* 클리어는 자동 부활·여유 구간·귀환 타이머까지 같이 (단계만 바꾸면 호텔로 가지 않는다) */
    if (NewPhase == EROPInGamePhase::Cleared || NewPhase == EROPInGamePhase::Returning)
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
        ROP_LOG(LogROPGame, Warning, TEXT("ROPReturnToHotel : unknown phase [%s] (Wiped / Returning / Aborted)"), *ReasonPhaseName);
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

void AROPGMInGame::ROPEndBossEntry()
{
#if !UE_BUILD_SHIPPING
    ROP_LOG(LogROPGame, Log, TEXT("ROPEndBossEntry"));
    EndBossEntry(true);
#endif
}

void AROPGMInGame::ROPGoToBossGate()
{
    /* Shipping에서도 서버 창(-NewConsole)의 명령 입력칸으로는 쓸 수 있게 한다. 클라이언트의 ServerExec는 엔진이 Shipping에서 막는다 */
#if !UE_BUILD_SHIPPING || UE_SERVER
    UWorld* World = GetWorld();
    TActorIterator<AROPBossGate> GateIt(World);
    if (!GateIt || !GameState)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ROPGoToBossGate : no boss gate in this map"));
        return;
    }

    /* 막의 설 자리에서 바깥쪽으로 물러난 줄에 가운데, 오른쪽, 왼쪽 순서로 세운다 */
    constexpr float BackDistance = 250.f;
    constexpr float SideSpacing = 130.f;
    const FTransform StandTransform = GateIt->GetStandTransform();
    const FRotator Facing(0.f, StandTransform.Rotator().Yaw, 0.f);
    const FVector Forward = Facing.Vector();
    const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);

    int32 MovedCount = 0;
    for (const APlayerState* PlayerState : GameState->PlayerArray)
    {
        AROPCharacterBase* PlayerCharacter = PlayerState ? Cast<AROPCharacterBase>(PlayerState->GetPawn()) : nullptr;
        if (!PlayerCharacter)
        {
            continue;
        }

        const int32 Side = (MovedCount % 2 == 1) ? (MovedCount + 1) / 2 : -MovedCount / 2;
        FVector Location = StandTransform.GetLocation() - Forward * BackDistance + Right * (SideSpacing * Side);

        /* 설 자리의 높이는 막 앞 바닥 기준이라, 물러난 자리의 바닥을 다시 찾는다 */
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPGoToBossGate), false, PlayerCharacter);
        if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.f, 0.f, 150.f), Location - FVector(0.f, 0.f, 300.f),
            FCollisionObjectQueryParams(ECC_WorldStatic), Params))
        {
            Location = Hit.ImpactPoint;
        }
        Location.Z += PlayerCharacter->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.f;

        PlayerCharacter->GetCharacterMovement()->StopMovementImmediately();
        PlayerCharacter->TeleportTo(Location, Facing, false, true);
        if (APlayerController* PlayerController = Cast<APlayerController>(PlayerCharacter->GetController()))
        {
            PlayerController->ClientSetRotation(Facing);
        }
        ++MovedCount;
    }

    ROP_LOG(LogROPGame, Log, TEXT("ROPGoToBossGate : moved %d player(s) to [%s]"), MovedCount, *GetNameSafe(*GateIt));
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

#pragma region [Boss Phase Reset]
void AROPGMInGame::HandleBossPhaseSwapping()
{
    const AROPGSInGame* InGameGS = GetInGameGameState();
    const AROPBossGate* Gate = BossFightGate.Get();
    if (!InGameGS || !Gate)
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Boss phase reset skipped : no boss gate remembered"));
        return;
    }

    TArray<USceneComponent*> ResetPoints = Gate->GetResetPoints();
    ResetPoints.RemoveAll([](const USceneComponent* Point) { return Point == nullptr; });
    if (ResetPoints.IsEmpty())
    {
        return;
    }

    int32 PlayerCount = 0;
    for (APlayerState* PlayerState : InGameGS->PlayerArray)
    {
        if (!PlayerState || PlayerState->IsInactive() || PlayerState->IsOnlyASpectator())
        {
            continue;
        }

        AROPCharacterBase* PlayerCharacter = Cast<AROPCharacterBase>(PlayerState->GetPawn());
        if (!PlayerCharacter)
        {
            continue;
        }

        /* 자리는 접속 순서대로 (자리가 모자라면 돌려 쓴다). 옮기는 것은 그 플레이어의 Ability가 한다 (서버가 발동, 본인 클라이언트도 실행).
           맵에 놓인 막의 컴포넌트라 클라이언트에서도 같은 것을 가리킨다 */
        USceneComponent* ResetPoint = ResetPoints[PlayerCount++ % ResetPoints.Num()];

        FGameplayEventData EventData;
        EventData.EventTag = ROPGameplayTags::Event_Character_BossPhaseReset;
        EventData.Instigator = PlayerCharacter;
        EventData.Target = PlayerCharacter;
        EventData.OptionalObject = ResetPoint;
        UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(PlayerCharacter, EventData.EventTag, EventData);

        const UAbilitySystemComponent* PlayerASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(PlayerCharacter);
        const bool bStarted = PlayerASC && PlayerASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_BossPhaseReset);
        if (!bStarted)
        {
            ROP_LOG(LogROPGame, Warning, TEXT("Boss phase reset : reset ability did not start (Player[%s] Point[%s])"),
                *PlayerState->GetPlayerName(), *GetNameSafe(ResetPoint));
        }
    }

    ROP_LOG(LogROPGame, Log, TEXT("Boss phase reset : Gate[%s] Players[%d]"), *GetNameSafe(Gate), PlayerCount);
}
#pragma endregion

#undef LOCTEXT_NAMESPACE
