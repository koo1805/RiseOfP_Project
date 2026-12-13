// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGSLobby.h"
#include <Net/UnrealNetwork.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Engine/Engine.h>
#include <GameFramework/PlayerState.h>
#include <LevelObject/Stargazer/ROPStargazer.h>

void AROPGSLobby::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPGSLobby, LobbyPhase);
    DOREPLIFETIME(AROPGSLobby, PhaseStartServerTime);
    DOREPLIFETIME(AROPGSLobby, Departure);
    DOREPLIFETIME(AROPGSLobby, DepartureDeadlineServerTime);
    DOREPLIFETIME(AROPGSLobby, DepartureGatheredCount);
    DOREPLIFETIME(AROPGSLobby, DeparturePlayerCount);
}

void AROPGSLobby::SetLobbyPhase(EROPLobbyPhase NewPhase)
{
    if (!HasAuthority() || LobbyPhase == NewPhase)
    {
        return;
    }

    const EROPLobbyPhase OldPhase = LobbyPhase;
    LobbyPhase = NewPhase;
    PhaseStartServerTime = GetServerWorldTimeSeconds();

    ROP_LOG(LogROPGame, Log, TEXT("Lobby phase : %s -> %s"),
        *UEnum::GetValueAsString(OldPhase), *UEnum::GetValueAsString(NewPhase));

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnLobbyPhaseChanged.Broadcast(LobbyPhase, OldPhase);
}

void AROPGSLobby::SetDeparture(const FROPLobbyDeparture& NewDeparture)
{
    if (!HasAuthority())
    {
        return;
    }

    Departure = NewDeparture;

    ROP_LOG(LogROPGame, Log, TEXT("Lobby departure : Destination[%s] Stargazer[%s] Initiator[%s]"),
        *Departure.DestinationId.ToString(), *GetNameSafe(Departure.Stargazer), *GetNameSafe(Departure.Initiator));

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnDepartureChanged.Broadcast();
}

void AROPGSLobby::ClearDeparture()
{
    SetDeparture(FROPLobbyDeparture());
}

void AROPGSLobby::SetDepartureDeadlineServerTime(double NewDeadline)
{
    if (HasAuthority())
    {
        DepartureDeadlineServerTime = NewDeadline;
    }
}

void AROPGSLobby::SetDepartureHeadcount(int32 NewGatheredCount, int32 NewPlayerCount)
{
    if (!HasAuthority())
    {
        return;
    }

    const uint8 ClampedGatheredCount = static_cast<uint8>(FMath::Clamp(NewGatheredCount, 0, 255));
    const uint8 ClampedPlayerCount = static_cast<uint8>(FMath::Clamp(NewPlayerCount, 0, 255));
    if (DepartureGatheredCount == ClampedGatheredCount && DeparturePlayerCount == ClampedPlayerCount)
    {
        return;
    }

    DepartureGatheredCount = ClampedGatheredCount;
    DeparturePlayerCount = ClampedPlayerCount;

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnDepartureHeadcountChanged.Broadcast();
}

void AROPGSLobby::ROPGameStatus()
{
#if !UE_BUILD_SHIPPING
    const FString Status = FString::Printf(TEXT("[%s] Lobby Phase[%s] Elapsed[%.1fs] Players[%d]"),
        HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
        *UEnum::GetValueAsString(LobbyPhase),
        GetServerWorldTimeSeconds() - PhaseStartServerTime,
        PlayerArray.Num());

    ROP_LOG(LogROPGame, Log, TEXT("%s"), *Status);

    if (GEngine && GetNetMode() != NM_DedicatedServer)
    {
        GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Cyan, Status);
    }
#endif
}

void AROPGSLobby::OnRep_LobbyPhase(EROPLobbyPhase OldPhase)
{
    OnLobbyPhaseChanged.Broadcast(LobbyPhase, OldPhase);
}

void AROPGSLobby::OnRep_Departure()
{
    OnDepartureChanged.Broadcast();
}

void AROPGSLobby::OnRep_DepartureHeadcount()
{
    OnDepartureHeadcountChanged.Broadcast();
}
