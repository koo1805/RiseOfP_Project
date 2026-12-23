// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameModeBase.h"
#include <Kismet/GameplayStatics.h>
#include <Player/Controller/ROPPlayerController.h>
#include <Player/State/ROPPlayerState.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Game/State/ROPGameStateBase.h>
#include <Player/HUD/ROPHUD.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>

#include "Item/Components/ROPInventoryManagerComponent.h"

AROPGameModeBase::AROPGameModeBase()
{
    GameStateClass = AROPGameStateBase::StaticClass();
    PlayerStateClass = AROPPlayerState::StaticClass();
    PlayerControllerClass = AROPPlayerController::StaticClass();
    DefaultPawnClass = AROPPlayerCharacter::StaticClass();
    HUDClass = AROPHUD::StaticClass();

    bUseSeamlessTravel = true;
}

void AROPGameModeBase::GrantErgoToAllPlayers(int32 Amount)
{
    if (Amount <= 0 || !GameState)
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

        if (UROPCurrencyManagerComponent* CurrencyManagerComponent = ROPPlayerState->GetCurrencyManagerComponent())
        {
            CurrencyManagerComponent->AddCurrency(ROPGameplayTags::Currency_Ergo, Amount);
        }
    }
}

void AROPGameModeBase::GrantItemsToAllPlayers(const TArray<FROPDropItem>& Items)
{
    if (Items.IsEmpty() || !GameState)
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

        if (UROPInventoryManagerComponent* InventoryManagerComponent = ROPPlayerState->GetInventoryManagerComponent())
        {
            InventoryManagerComponent->GrantItems(Items);
        }
    }
}

FString AROPGameModeBase::InitNewPlayer(APlayerController* NewPlayerController, const FUniqueNetIdRepl& UniqueId, const FString& Options, const FString& Portal)
{
    FString ErrorMessage = Super::InitNewPlayer(NewPlayerController, UniqueId, Options, Portal);
    if (!ErrorMessage.IsEmpty())
    {
        return ErrorMessage;
    }

    /* 플레이어가 지정한 닉네임 설정 */
    FString NewPlayerName = UGameplayStatics::ParseOption(Options, TEXT("PlayerCustomName"));
    if (!NewPlayerName.IsEmpty())
    {
        ChangeName(NewPlayerController, NewPlayerName, false);
    }

    return ErrorMessage;
}

void AROPGameModeBase::HandleSeamlessTravelPlayer(AController*& C)
{
    ROP_LOG(LogROPGame, Log, TEXT("Begin, PC[%p], Name[%s]"), static_cast<const void*>(C), *GetNameSafe(C));

    Super::HandleSeamlessTravelPlayer(C);

    ROP_LOG(LogROPGame, Log, TEXT("End, PC[%p], Name[%s]"), static_cast<const void*>(C), *GetNameSafe(C));
}

void AROPGameModeBase::PostSeamlessTravel()
{
    ROP_LOG(LogROPGame, Log, TEXT("Begin"));

    Super::PostSeamlessTravel();

    ROP_LOG(LogROPGame, Log, TEXT("End"));
}

void AROPGameModeBase::StartToLeaveMap()
{
    ROP_LOG(LogROPGame, Log, TEXT("Begin"));

    Super::StartToLeaveMap();

    ROP_LOG(LogROPGame, Log, TEXT("End"));
}
