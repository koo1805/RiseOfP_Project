// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGameModeBase.h"
#include <Kismet/GameplayStatics.h>
#include <Player/Controller/ROPPlayerController.h>
#include <Player/State/ROPPlayerState.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Game/State/ROPGameStateBase.h>
#include <Game/Components/ROPPlayerSaveComponent.h>
#include <Player/HUD/ROPHUD.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <AbilitySystemBlueprintLibrary.h>

AROPGameModeBase::AROPGameModeBase()
{
    GameStateClass = AROPGameStateBase::StaticClass();
    PlayerStateClass = AROPPlayerState::StaticClass();
    PlayerControllerClass = AROPPlayerController::StaticClass();
    DefaultPawnClass = AROPPlayerCharacter::StaticClass();
    HUDClass = AROPHUD::StaticClass();

    PlayerSaveComponent = CreateDefaultSubobject<UROPPlayerSaveComponent>(TEXT("PlayerSaveComponent"));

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

void AROPGameModeBase::PreLoginAsync(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, const FOnPreLoginCompleteDelegate& OnComplete)
{
    PlayerSaveComponent->VerifyAccount(Options, [WeakThis = TWeakObjectPtr<AROPGameModeBase>(this), Options, Address, UniqueId, OnComplete]()
    {
        auto Finish = [WeakThis, Options, Address, UniqueId, OnComplete]()
        {
            if (AROPGameModeBase* GameMode = WeakThis.Get())
            {
                GameMode->FinishPreLogin(Options, Address, UniqueId, OnComplete);
            }
            else
            {
                OnComplete.ExecuteIfBound(TEXT("Server is changing the map."));
            }
        };

        /* 어차피 받지 않을 접속(출발 중, 필드) 때문에 플레이 중인 접속을 내보내지 않는다 */
        if (WeakThis.IsValid() && WeakThis->IsAcceptingNewPlayers())
        {
            WeakThis->PlayerSaveComponent->KickPreviousConnection(Options, Finish);
        }
        else
        {
            Finish();
        }
    });
}

void AROPGameModeBase::FinishPreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, const FOnPreLoginCompleteDelegate& OnComplete)
{
    /* 인원, 진행 단계 등 기존 접속 검사. 거절할 플레이어의 데이터는 불러오지 않는다 */
    FString ErrorMessage;
    PreLogin(Options, Address, UniqueId, ErrorMessage);
    if (!ErrorMessage.IsEmpty())
    {
        OnComplete.ExecuteIfBound(ErrorMessage);
        return;
    }

    /* 불러오지 못해도 접속은 허락한다 (초기 아이템으로 시작하고 저장하지 않는다) */
    PlayerSaveComponent->LoadBeforeLogin(Options, [OnComplete]()
    {
        OnComplete.ExecuteIfBound(FString());
    });
}

void AROPGameModeBase::InitSeamlessTravelPlayer(AController* NewController)
{
    Super::InitSeamlessTravelPlayer(NewController);

    PlayerSaveComponent->SetupTravelPlayer(NewController ? NewController->GetPlayerState<AROPPlayerState>() : nullptr);

    if (NewController)
    {
        ArrivingPlayers.Add(NewController);
    }
}

#pragma region [Travel Motion]
void AROPGameModeBase::StartTravelDeparture() const
{
    if (!GameState)
    {
        return;
    }

    for (const APlayerState* PlayerState : GameState->PlayerArray)
    {
        APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr;
        if (!Pawn)
        {
            continue;
        }

        FGameplayEventData EventData;
        EventData.EventTag = ROPGameplayTags::Event_Character_Travel_Depart;
        EventData.Instigator = Pawn;
        EventData.Target = Pawn;
        UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Pawn, EventData.EventTag, EventData);
    }
}

APawn* AROPGameModeBase::SpawnDefaultPawnAtTransform_Implementation(AController* NewPlayer, const FTransform& SpawnTransform)
{
    APawn* NewPawn = Super::SpawnDefaultPawnAtTransform_Implementation(NewPlayer, SpawnTransform);

    /* 조종을 시작하기 전에 숨겨야 클라이언트가 처음 받을 때부터 숨겨져 있다 */
    if (NewPawn && ArrivingPlayers.Remove(NewPlayer) > 0)
    {
        if (AROPPlayerController* ROPPlayerController = Cast<AROPPlayerController>(NewPlayer))
        {
            ROPPlayerController->PrepareTravelArrival(NewPawn);
        }
    }

    return NewPawn;
}
#pragma endregion

void AROPGameModeBase::Logout(AController* Exiting)
{
    PlayerSaveComponent->SavePlayer(Exiting ? Exiting->GetPlayerState<AROPPlayerState>() : nullptr, TEXT("Logout"));

    Super::Logout(Exiting);
}

void AROPGameModeBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    /* 맵 이동은 StartToLeaveMap에서 저장했다 */
    if (EndPlayReason != EEndPlayReason::LevelTransition)
    {
        PlayerSaveComponent->SaveAllPlayers(TEXT("ServerShutdown"));
    }

    Super::EndPlay(EndPlayReason);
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

    /* 시작 인벤토리 구성 : 저장된 데이터 또는 초기 아이템 */
    PlayerSaveComponent->SetupNewPlayer(NewPlayerController->GetPlayerState<AROPPlayerState>(), Options);

    /* 에디터에서 맵을 바로 플레이할 때는 시험이 늦어지지 않게 건너뛴다 */
    if (bPlayArrivalOnLogin && !GetWorld()->IsPlayInEditor())
    {
        ArrivingPlayers.Add(NewPlayerController);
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

    /* 출발과 호텔 복귀. 이동 도중에 접속이 끊겨도 여기까지는 남는다 */
    PlayerSaveComponent->SaveAllPlayers(TEXT("LeaveMap"));

    Super::StartToLeaveMap();

    ROP_LOG(LogROPGame, Log, TEXT("End"));
}
