// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGameSession.h"
#include <GameFramework/PlayerController.h>
#include <GameFramework/PlayerState.h>
#include <Kismet/GameplayStatics.h>
#include <Game/Mode/Lobby/ROPGMLobby.h>
#include <Game/Mode/InGame/ROPGMInGame.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPGameSession::AROPGameSession()
{
}

void AROPGameSession::InitOptions(const FString& Options)
{
    Super::InitOptions(Options);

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
            ErrorMessage = TEXT("Lobby is traveling to the expedition.");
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
}

void AROPGameSession::NotifyLogout(const APlayerController* PC)
{
    ROP_LOG(LogROPGame, Log, TEXT("Player left : %s"),
        PC && PC->PlayerState ? *PC->PlayerState->GetPlayerName() : TEXT("None"));

    Super::NotifyLogout(PC);
}

bool AROPGameSession::KickPlayer(APlayerController* KickedPlayer, const FText& KickReason)
{
    ROP_LOG(LogROPGame, Warning, TEXT("Kick : %s, Reason[%s]"),
        KickedPlayer && KickedPlayer->PlayerState ? *KickedPlayer->PlayerState->GetPlayerName() : *GetNameSafe(KickedPlayer),
        *KickReason.ToString());

    return Super::KickPlayer(KickedPlayer, KickReason);
}
