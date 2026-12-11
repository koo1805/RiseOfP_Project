// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGMLobby.h"
#include <Game/State/Lobby/ROPGSLobby.h>
#include <Game/Session/ROPGameSession.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPGMLobby::AROPGMLobby()
{
    GameStateClass = AROPGSLobby::StaticClass();
    GameSessionClass = AROPGameSession::StaticClass();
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

    return LobbyGS->GetLobbyPhase() != EROPLobbyPhase::Traveling;
}

void AROPGMLobby::InitGameState()
{
    Super::InitGameState();

    if (AROPGSLobby* LobbyGS = GetLobbyGameState())
    {
        LobbyGS->SetLobbyPhase(EROPLobbyPhase::Gathering);
    }
}

bool AROPGMLobby::StartExpedition()
{
    AROPGSLobby* LobbyGS = GetLobbyGameState();
    if (!LobbyGS || LobbyGS->GetLobbyPhase() == EROPLobbyPhase::Traveling)
    {
        return false;
    }

    if (ExpeditionMap.IsNull())
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ExpeditionMap is not set."));
        return false;
    }

    const FString MapURL = ExpeditionMap.ToSoftObjectPath().GetLongPackageName();
    LobbyGS->SetLobbyPhase(EROPLobbyPhase::Traveling);

    ROP_LOG(LogROPGame, Log, TEXT("ServerTravel : %s"), *MapURL);

    if (!GetWorld()->ServerTravel(MapURL, false))
    {
        ROP_LOG(LogROPGame, Warning, TEXT("ServerTravel failed : %s"), *MapURL);
        LobbyGS->SetLobbyPhase(EROPLobbyPhase::Gathering);
        return false;
    }

    return true;
}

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
