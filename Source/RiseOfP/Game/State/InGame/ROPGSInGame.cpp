// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGSInGame.h"
#include <Net/UnrealNetwork.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Engine/Engine.h>

void AROPGSInGame::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPGSInGame, InGamePhase);
    DOREPLIFETIME(AROPGSInGame, PhaseStartServerTime);
    DOREPLIFETIME(AROPGSInGame, NumArrivedPlayers);
    DOREPLIFETIME(AROPGSInGame, NumExpectedPlayers);
}

void AROPGSInGame::SetInGamePhase(EROPInGamePhase NewPhase)
{
    if (!HasAuthority() || InGamePhase == NewPhase)
    {
        return;
    }

    const EROPInGamePhase OldPhase = InGamePhase;
    InGamePhase = NewPhase;
    PhaseStartServerTime = GetServerWorldTimeSeconds();

    ROP_LOG(LogROPGame, Log, TEXT("InGame phase : %s -> %s"),
        *UEnum::GetValueAsString(OldPhase), *UEnum::GetValueAsString(NewPhase));

    /* 서버는 OnRep이 오지 않으므로 직접 알린다. */
    OnInGamePhaseChanged.Broadcast(InGamePhase, OldPhase);
}

void AROPGSInGame::SetArrivalCount(int32 NewNumArrived, int32 NewNumExpected)
{
    if (!HasAuthority() || (NumArrivedPlayers == NewNumArrived && NumExpectedPlayers == NewNumExpected))
    {
        return;
    }

    NumArrivedPlayers = NewNumArrived;
    NumExpectedPlayers = NewNumExpected;

    OnArrivalCountChanged.Broadcast(NumArrivedPlayers, NumExpectedPlayers);
}

void AROPGSInGame::OnRep_InGamePhase(EROPInGamePhase OldPhase)
{
    OnInGamePhaseChanged.Broadcast(InGamePhase, OldPhase);
}

void AROPGSInGame::OnRep_ArrivalCount()
{
    OnArrivalCountChanged.Broadcast(NumArrivedPlayers, NumExpectedPlayers);
}

void AROPGSInGame::ROPGameStatus()
{
#if !UE_BUILD_SHIPPING
    const FString Status = FString::Printf(TEXT("[%s] InGame Phase[%s] Elapsed[%.1fs] Arrived[%d / %d] Players[%d]"),
        HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
        *UEnum::GetValueAsString(InGamePhase),
        GetServerWorldTimeSeconds() - PhaseStartServerTime,
        NumArrivedPlayers, NumExpectedPlayers, PlayerArray.Num());

    ROP_LOG(LogROPGame, Log, TEXT("%s"), *Status);

    if (GEngine && GetNetMode() != NM_DedicatedServer)
    {
        GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Cyan, Status);
    }
#endif
}
