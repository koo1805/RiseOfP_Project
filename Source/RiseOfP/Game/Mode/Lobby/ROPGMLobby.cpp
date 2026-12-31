// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGMLobby.h"
#include <Game/State/Lobby/ROPGSLobby.h>
#include <Game/Components/ROPPlayerSaveComponent.h>
#include <Game/Session/ROPGameSession.h>
#include <GameFramework/PlayerState.h>
#include <GameFramework/Pawn.h>
#include <TimerManager.h>
#include <LevelObject/Stargazer/ROPStargazer.h>
#include <Data/Travel/ROPTravelDestinationData.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPGMLobby::AROPGMLobby()
{
    GameStateClass = AROPGSLobby::StaticClass();
    GameSessionClass = AROPGameSession::StaticClass();

    /* 호텔에서는 장비를 바꾸거나 재화를 쓸 때마다 저장한다 */
    GetPlayerSaveComponent()->SetSaveOnChange(true);

    /* 처음 접속해 호텔에 들어올 때도 도착 연출로 나타난다 */
    bPlayArrivalOnLogin = true;
}

void AROPGMLobby::InitGameState()
{
    Super::InitGameState();

    if (AROPGSLobby* LobbyGS = GetLobbyGameState())
    {
        LobbyGS->SetLobbyPhase(EROPLobbyPhase::Gathering);
    }
}

void AROPGMLobby::Logout(AController* Exiting)
{
    /* 출발을 시작한 플레이어가 나가면 취소할 사람이 없다 → 출발 준비를 접는다 */
    const AROPGSLobby* LobbyGS = GetLobbyGameState();
    const APlayerState* ExitingState = Exiting ? Exiting->PlayerState.Get() : nullptr;
    if (LobbyGS && ExitingState)
    {
        const EROPLobbyPhase Phase = LobbyGS->GetLobbyPhase();
        const bool bDeparting = Phase == EROPLobbyPhase::Assembling || Phase == EROPLobbyPhase::AllReady;
        if (bDeparting && LobbyGS->GetDeparture().Initiator.Get() == ExitingState)
        {
            ROP_LOG(LogROPGame, Log, TEXT("Departure canceled : initiator[%s] left."), *ExitingState->GetPlayerName());
            StopDeparture();
        }
    }

    Super::Logout(Exiting);
}

bool AROPGMLobby::IsAcceptingNewPlayers() const
{
    const AROPGSLobby* LobbyGS = GetLobbyGameState();
    if (!LobbyGS)
    {
        /* 설정 실수(GameStateClass가 AROPGSLobby가 아님) → 진행 상태를 알 수 없으므로 거부 */
        ROP_LOG(LogROPGame, Error, TEXT("Lobby GameState missing (GameStateClass[%s] is not AROPGSLobby). Rejecting login."), *GetNameSafe(GameStateClass));
        return false;
    }

    /* 출발 카운트다운 중과 이동 중에는 받지 않는다 (출발 준비 단계까지는 받는다 → 들어온 사람은 고리로 오면 된다) */
    const EROPLobbyPhase Phase = LobbyGS->GetLobbyPhase();
    return Phase != EROPLobbyPhase::AllReady && Phase != EROPLobbyPhase::Departing && Phase != EROPLobbyPhase::Traveling;
}

bool AROPGMLobby::StartExpedition()
{
    const AROPGSLobby* LobbyGS = GetLobbyGameState();
    if (!LobbyGS || LobbyGS->GetLobbyPhase() == EROPLobbyPhase::Departing || LobbyGS->GetLobbyPhase() == EROPLobbyPhase::Traveling)
    {
        return false;
    }

    /* 출발 준비 중이었으면 접고 바로 떠난다 */
    return BeginDepartureMotion(ExpeditionMap);
}

#pragma region [Departure]
bool AROPGMLobby::RequestDeparture(AController* Requester, AROPStargazer* Stargazer, const FROPTravelDestinationId& DestinationId)
{
    AROPGSLobby* LobbyGS = GetLobbyGameState();
    APlayerState* RequesterState = Requester ? Requester->GetPlayerState<APlayerState>() : nullptr;
    if (!LobbyGS || !RequesterState || !Stargazer)
    {
        return false;
    }

    /* 평소 로비에서만 시작할 수 있다 (이미 출발 준비·카운트다운·이동 중이면 거절) */
    if (LobbyGS->GetLobbyPhase() != EROPLobbyPhase::Gathering)
    {
        ROP_LOG(LogROPGame, Log, TEXT("Departure request rejected : phase[%s] Requester[%s]"),
            *UEnum::GetValueAsString(LobbyGS->GetLobbyPhase()), *RequesterState->GetPlayerName());
        return false;
    }

    /* 클라이언트가 보낸 값은 믿지 않는다 : 그 별바라기의 지역 목록에서 다시 찾는다 */
    const UROPTravelDestinationData* DestinationData = Stargazer->GetTravelDestinations();
    const FROPTravelDestination* Destination = DestinationData ? DestinationData->FindDestination(DestinationId) : nullptr;
    if (!Destination || Destination->Map.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Departure request rejected : destination[%s] not found or has no map. Stargazer[%s]"),
            *DestinationId.ToString(), *GetNameSafe(Stargazer));
        return false;
    }

    FROPLobbyDeparture Departure;
    Departure.DestinationId = DestinationId;
    Departure.Stargazer = Stargazer;
    Departure.Initiator = RequesterState;
    LobbyGS->SetDeparture(Departure);
    LobbyGS->SetDepartureDeadlineServerTime(0.0);
    LobbyGS->SetLobbyPhase(EROPLobbyPhase::Assembling);

    /* 모인 인원 안내가 처음부터 맞게 보이도록 한 번 세어 둔다 */
    int32 GatheredCount = 0;
    int32 PlayerCount = 0;
    CountPlayersInDepartureRing(GatheredCount, PlayerCount);
    LobbyGS->SetDepartureHeadcount(GatheredCount, PlayerCount);

    /* 고리 안 인원을 주기적으로 확인한다 */
    GetWorldTimerManager().SetTimer(DepartureTimerHandle, this, &ThisClass::UpdateDeparture, DepartureCheckInterval, true);
    return true;
}

bool AROPGMLobby::CancelDeparture(AController* Requester)
{
    const AROPGSLobby* LobbyGS = GetLobbyGameState();
    const APlayerState* RequesterState = Requester ? Requester->PlayerState.Get() : nullptr;
    if (!LobbyGS || !RequesterState)
    {
        return false;
    }

    const EROPLobbyPhase Phase = LobbyGS->GetLobbyPhase();
    if (Phase != EROPLobbyPhase::Assembling && Phase != EROPLobbyPhase::AllReady)
    {
        return false;
    }

    /* 출발을 시작한 플레이어만 취소할 수 있다 */
    if (LobbyGS->GetDeparture().Initiator.Get() != RequesterState)
    {
        ROP_LOG(LogROPGame, Log, TEXT("Departure cancel rejected : Requester[%s] is not the initiator."), *RequesterState->GetPlayerName());
        return false;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Departure canceled by [%s]"), *RequesterState->GetPlayerName());
    StopDeparture();
    return true;
}

void AROPGMLobby::UpdateDeparture()
{
    AROPGSLobby* LobbyGS = GetLobbyGameState();
    if (!LobbyGS)
    {
        return;
    }

    const EROPLobbyPhase Phase = LobbyGS->GetLobbyPhase();

    /* 접속한 전원(1명 이상)이 고리 안이면 출발할 수 있다. 센 인원은 안내 표시용으로 복제한다 */
    int32 GatheredCount = 0;
    int32 PlayerCount = 0;
    CountPlayersInDepartureRing(GatheredCount, PlayerCount);
    LobbyGS->SetDepartureHeadcount(GatheredCount, PlayerCount);
    const bool bAllInRing = PlayerCount > 0 && GatheredCount == PlayerCount;

    if (Phase == EROPLobbyPhase::Assembling)
    {
        /* 전원이 모였다 → 카운트다운 시작 */
        if (bAllInRing)
        {
            LobbyGS->SetDepartureDeadlineServerTime(LobbyGS->GetServerWorldTimeSeconds() + DepartureCountdownTime);
            LobbyGS->SetLobbyPhase(EROPLobbyPhase::AllReady);
        }
        return;
    }

    if (Phase != EROPLobbyPhase::AllReady)
    {
        /* 출발 준비 중이 아닌데 타이머가 남아 있다 */
        GetWorldTimerManager().ClearTimer(DepartureTimerHandle);
        return;
    }

    /* 카운트다운 중 누가 고리 밖으로 나갔다 → 취소하고 다시 모이기를 기다린다 (다시 모이면 처음부터 센다) */
    if (!bAllInRing)
    {
        LobbyGS->SetDepartureDeadlineServerTime(0.0);
        LobbyGS->SetLobbyPhase(EROPLobbyPhase::Assembling);
        return;
    }

    /* 카운트다운 중.. */
    if (LobbyGS->GetServerWorldTimeSeconds() < LobbyGS->GetDepartureDeadlineServerTime())
    {
        return;
    }

    /* 시각이 됐다 → 고른 지역의 맵으로 이동 */
    const FROPLobbyDeparture& Departure = LobbyGS->GetDeparture();
    const UROPTravelDestinationData* DestinationData = Departure.Stargazer ? Departure.Stargazer->GetTravelDestinations() : nullptr;
    const FROPTravelDestination* Destination = DestinationData ? DestinationData->FindDestination(Departure.DestinationId) : nullptr;

    if (!Destination || !BeginDepartureMotion(Destination->Map))
    {
        /* 출발하지 못했다 → 평소 로비로 되돌린다 */
        StopDeparture();
    }
}

bool AROPGMLobby::BeginDepartureMotion(const TSoftObjectPtr<UWorld>& Map)
{
    AROPGSLobby* LobbyGS = GetLobbyGameState();
    if (!LobbyGS)
    {
        return false;
    }

    if (Map.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Travel map is not set."));
        return false;
    }

    GetWorldTimerManager().ClearTimer(DepartureTimerHandle);
    PendingTravelMap = Map;
    LobbyGS->SetLobbyPhase(EROPLobbyPhase::Departing);

    if (DepartureMotionTime <= 0.f)
    {
        HandleDepartureMotionFinished();
        return true;
    }

    StartTravelDeparture();
    GetWorldTimerManager().SetTimer(DepartureMotionTimerHandle, this, &ThisClass::HandleDepartureMotionFinished, DepartureMotionTime, false);
    return true;
}

void AROPGMLobby::HandleDepartureMotionFinished()
{
    /* 연출 중에 모두 나갔으면 이동하지 않는다. 이동하지 못하면 평소 로비로 (사라진 캐릭터는 출발 Ability가 스스로 되돌린다) */
    if (GetNumPlayers() == 0 || !TravelToMap(PendingTravelMap))
    {
        StopDeparture();
    }
}

void AROPGMLobby::CountPlayersInDepartureRing(int32& OutGatheredCount, int32& OutPlayerCount) const
{
    OutGatheredCount = 0;
    OutPlayerCount = 0;

    const AROPGSLobby* LobbyGS = GetLobbyGameState();
    const AROPStargazer* Stargazer = LobbyGS ? LobbyGS->GetDeparture().Stargazer.Get() : nullptr;
    if (!Stargazer)
    {
        return;
    }

    const FVector RingCenter = Stargazer->GetActorLocation();
    const float RingRadiusSquared = FMath::Square(Stargazer->GetDepartureRingRadius());

    for (const APlayerState* PlayerState : LobbyGS->PlayerArray)
    {
        /* 접속이 끊겨 보관 중인 상태와 관전자는 세지 않는다 */
        if (!PlayerState || PlayerState->IsInactive() || PlayerState->IsSpectator())
        {
            continue;
        }

        ++OutPlayerCount;

        /* 캐릭터가 아직 없는 플레이어(막 접속)는 고리 밖으로 본다. 높이 차이는 보지 않는다 */
        const APawn* Pawn = PlayerState->GetPawn();
        if (Pawn && FVector::DistSquared2D(Pawn->GetActorLocation(), RingCenter) <= RingRadiusSquared)
        {
            ++OutGatheredCount;
        }
    }
}

void AROPGMLobby::StopDeparture()
{
    GetWorldTimerManager().ClearTimer(DepartureTimerHandle);
    GetWorldTimerManager().ClearTimer(DepartureMotionTimerHandle);
    PendingTravelMap.Reset();

    if (AROPGSLobby* LobbyGS = GetLobbyGameState())
    {
        LobbyGS->SetDepartureDeadlineServerTime(0.0);
        LobbyGS->SetDepartureHeadcount(0, 0);
        LobbyGS->ClearDeparture();
        LobbyGS->SetLobbyPhase(EROPLobbyPhase::Gathering);
    }
}

bool AROPGMLobby::TravelToMap(const TSoftObjectPtr<UWorld>& Map)
{
    AROPGSLobby* LobbyGS = GetLobbyGameState();
    if (!LobbyGS)
    {
        return false;
    }

    if (Map.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("Travel map is not set."));
        return false;
    }

    /* 단계를 먼저 바꾼다 (이동이 시작되면 새 접속을 받지 않는다). 실패하면 원래 단계로 되돌린다 */
    const EROPLobbyPhase PreviousPhase = LobbyGS->GetLobbyPhase();
    const FString MapURL = Map.ToSoftObjectPath().GetLongPackageName();
    LobbyGS->SetLobbyPhase(EROPLobbyPhase::Traveling);

    ROP_LOG(LogROPGame, Log, TEXT("ServerTravel : %s"), *MapURL);

    if (!GetWorld()->ServerTravel(MapURL, false))
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ServerTravel failed : %s"), *MapURL);
        LobbyGS->SetLobbyPhase(PreviousPhase);
        return false;
    }

    return true;
}
#pragma endregion

void AROPGMLobby::ROPStartExpedition()
{
#if !UE_BUILD_SHIPPING
    const bool bStarted = StartExpedition();
    ROP_LOG(LogROPGame, Log, TEXT("ROPStartExpedition : %s"), bStarted ? TEXT("traveling") : TEXT("failed (already traveling or ExpeditionMap not set)"));
#endif
}

AROPGSLobby* AROPGMLobby::GetLobbyGameState() const
{
    return GetGameState<AROPGSLobby>();
}
