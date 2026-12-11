// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGSLobby.h"
#include <Net/UnrealNetwork.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Engine/Engine.h>

void AROPGSLobby::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPGSLobby, LobbyPhase);
    DOREPLIFETIME(AROPGSLobby, PhaseStartServerTime);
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

void AROPGSLobby::OnRep_LobbyPhase(EROPLobbyPhase OldPhase)
{
    OnLobbyPhaseChanged.Broadcast(LobbyPhase, OldPhase);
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
