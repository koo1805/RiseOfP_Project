// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPPlayerSaveComponent.h"
#include <Containers/Ticker.h>
#include <Engine/World.h>
#include <GameFramework/GameModeBase.h>
#include <GameFramework/GameSession.h>
#include <GameFramework/GameStateBase.h>
#include <GameFramework/PlayerController.h>
#include <Kismet/GameplayStatics.h>
#include <TimerManager.h>
#include <Game/PlayerData/ROPPlayerDataSubsystem.h>
#include <Game/PlayerData/ROPPlayerSaveConverter.h>
#include <Game/Session/ROPEOSIdToken.h>
#include <Item/Components/ROPInventoryManagerComponent.h>
#include <Player/Currency/ROPCurrencyManagerComponent.h>
#include <Player/Growth/ROPGrowthManagerComponent.h>
#include <Player/State/ROPPlayerState.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPPlayerSaveComponent::UROPPlayerSaveComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

#pragma region[Member Functions]
void UROPPlayerSaveComponent::VerifyAccount(const FString& Options, TFunction<void()> OnReady)
{
    if (!FROPEOSIdToken::CanVerify())
    {
        OnReady();
        return;
    }

    FROPEOSIdToken::VerifyLoginOptions(GetWorld(), Options,
        [WeakThis = TWeakObjectPtr<UROPPlayerSaveComponent>(this), Options, OnReady = MoveTemp(OnReady)](const FString& AccountId)
    {
        /* 확인하는 사이 맵이 바뀌었어도 접속 응답은 해야 한다 */
        if (!WeakThis.IsValid())
        {
            OnReady();
            return;
        }

        /* 접속을 허락한 뒤 시작 인벤토리를 구성할 때(SetupNewPlayer)도 필요하므로 보관한다 */
        const FString Token = FROPEOSIdToken::GetToken(Options);
        if (AccountId.IsEmpty())
        {
            WeakThis->VerifiedAccounts.Remove(Token);
        }
        else
        {
            WeakThis->VerifiedAccounts.Add(Token, AccountId);
        }

        OnReady();
    });
}

void UROPPlayerSaveComponent::KickPreviousConnection(const FString& Options, TFunction<void()> OnReady)
{
    /* 엔진은 마지막 데이터가 전달될 때까지 접속을 조금 더 유지한다. 응답 없는 접속이면 이 시간까지 걸린다 */
    constexpr double MaxWaitSeconds = 5.0;
    constexpr float CheckInterval = 0.1f;

    /* 닉네임은 본인 확인이 안 되므로, 계정을 확인한 서버에서만 내보낸다 */
    const FString SavePlayerId = MakeSavePlayerId(Options);
    AROPPlayerState* PreviousPlayer = FROPEOSIdToken::CanVerify() ? FindConnectedPlayer(SavePlayerId, nullptr) : nullptr;
    if (!PreviousPlayer)
    {
        OnReady();
        return;
    }

    KickForNewConnection(PreviousPlayer);

    /* 내보낸 접속은 바로 사라지지 않는다. 남아 있으면 인원에 포함되므로 정리될 때까지 기다린다 (맵이 바뀌어도 응답하도록 월드 타이머 대신 쓴다) */
    const double EndTime = FPlatformTime::Seconds() + MaxWaitSeconds;
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [WeakThis = TWeakObjectPtr<UROPPlayerSaveComponent>(this), SavePlayerId, EndTime, OnReady = MoveTemp(OnReady)](float)
    {
        if (WeakThis.IsValid() && FPlatformTime::Seconds() < EndTime && WeakThis->FindConnectedPlayer(SavePlayerId, nullptr))
        {
            return true;
        }

        OnReady();
        return false;
    }), CheckInterval);
}

void UROPPlayerSaveComponent::KickForNewConnection(AROPPlayerState* PreviousPlayer)
{
    const AGameModeBase* GameMode = GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr;
    APlayerController* PreviousController = PreviousPlayer->GetPlayerController();
    if (!GameMode || !GameMode->GameSession || !PreviousController)
    {
        return;
    }

    UE_LOG(LogROPGame, Log, TEXT("[PlayerData] Same account connected again, removing the previous connection : %s"), *PreviousPlayer->GetPlayerName());
    GameMode->GameSession->KickPlayer(PreviousController, NSLOCTEXT("ROPPlayerSave", "SameAccount", "같은 계정으로 다시 접속하여\n이전 접속이 종료되었습니다."));
}

void UROPPlayerSaveComponent::LoadBeforeLogin(const FString& Options, TFunction<void()> OnReady)
{
    UROPPlayerDataSubsystem* PlayerDataSubsystem = UROPPlayerDataSubsystem::Get(this);
    const FString SavePlayerId = MakeSavePlayerId(Options);
    if (!PlayerDataSubsystem || !PlayerDataSubsystem->IsAvailable() || SavePlayerId.IsEmpty())
    {
        OnReady();
        return;
    }

    /* 같은 플레이어가 이미 접속 중이면(끊긴 접속이 아직 남은 재접속 등) 그 상태를 먼저 저장한다. 저장이 끝난 뒤에 불러온다 */
    if (AROPPlayerState* ConnectedPlayer = FindConnectedPlayer(SavePlayerId, nullptr))
    {
        SavePlayer(ConnectedPlayer, TEXT("SameIdLogin"));
    }

    PlayerDataSubsystem->PrepareLogin(SavePlayerId, MoveTemp(OnReady));
}

void UROPPlayerSaveComponent::SetupNewPlayer(AROPPlayerState* PlayerState, const FString& Options)
{
    UROPInventoryManagerComponent* InventoryManagerComponent = PlayerState ? PlayerState->GetInventoryManagerComponent() : nullptr;
    if (!InventoryManagerComponent)
    {
        return;
    }

    UROPPlayerDataSubsystem* PlayerDataSubsystem = UROPPlayerDataSubsystem::Get(this);
    const FString SavePlayerId = MakeSavePlayerId(Options);
    const bool bUseSave = PlayerDataSubsystem && PlayerDataSubsystem->IsAvailable() && !SavePlayerId.IsEmpty();

    /* 저장소를 쓰지 않는 서버(PIE 등)와 저장 ID가 없는 플레이어(EOS 계정 확인 실패 등)는 항상 초기 아이템 */
    FROPPlayerSaveData SaveData;
    const EROPPlayerDataLoadResult Result = bUseSave
        ? PlayerDataSubsystem->TakePreparedLogin(SavePlayerId, SaveData) : EROPPlayerDataLoadResult::Failed;

    bool bCanSave = false;
    bool bCostumeGranted = false;
    switch (Result)
    {
        case EROPPlayerDataLoadResult::Loaded:
        {
            /* 접속도 호텔에 들어오는 것이므로 맵을 옮길 때와 같이 소모품을 보충한다 */
            bCanSave = FROPPlayerSaveConverter::Apply(SaveData, *PlayerState, true);

            /* 기본 의상이 생기기 전에 저장한 계정 */
            bCostumeGranted = bCanSave && InventoryManagerComponent->GrantMissingStartingCostumes();
            break;
        }
        case EROPPlayerDataLoadResult::NewPlayer:
        {
            bCanSave = true;
            break;
        }
        case EROPPlayerDataLoadResult::Failed:
        {
            break;
        }
    }

    /* 불러온 데이터로 구성하지 못했으면(새 계정, 불러오기 실패, 읽을 수 없는 데이터) 초기 아이템으로 시작한다 */
    if (!InventoryManagerComponent->HasInventoryData())
    {
        InventoryManagerComponent->SetupStartingItems();
    }

    if (bCanSave)
    {
        /* 같은 ID로 남아 있던 접속은 더 저장하지 않는다 (나중에 끊기면서 새 접속의 데이터를 덮어쓰지 않게) */
        if (AROPPlayerState* PreviousPlayer = FindConnectedPlayer(SavePlayerId, PlayerState))
        {
            UE_LOG(LogROPGame, Warning, TEXT("[PlayerData] Saving moved to the new connection : PlayerId[%s]"), *SavePlayerId);
            PreviousPlayer->SetSavePlayerId(FString());

            /* 거의 동시에 두 번 접속해서 서로를 미리 찾지 못한 경우 */
            if (FROPEOSIdToken::CanVerify())
            {
                KickForNewConnection(PreviousPlayer);
            }
        }

        PlayerState->SetSavePlayerId(SavePlayerId);
    }
    else if (bUseSave)
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Playing without saving (load failed) : PlayerId[%s]"), *SavePlayerId);
    }

    /* 저장소를 쓰는 서버인데 저장할 수 없는 플레이어(불러오기 실패, 계정 확인 실패)는 본인에게 알린다 */
    PlayerState->SetNotifySaveDisabled(!bCanSave && PlayerDataSubsystem && PlayerDataSubsystem->IsAvailable());

    UE_LOG(LogROPGame, Log, TEXT("[PlayerData] New player : %s, Result[%s], Save[%d]"), *PlayerState->GetPlayerName(),
        Result == EROPPlayerDataLoadResult::Loaded ? TEXT("Loaded") : Result == EROPPlayerDataLoadResult::NewPlayer ? TEXT("NewPlayer") : TEXT("StartingItems"),
        bCanSave);

    WatchChanges(PlayerState);
    /* 지급은 변경 구독보다 먼저 일어나므로 직접 저장을 요청한다 */
    if (Result == EROPPlayerDataLoadResult::NewPlayer || bCostumeGranted)
    {
        MarkChanged(PlayerState);
    }
}

void UROPPlayerSaveComponent::SetupTravelPlayer(AROPPlayerState* PlayerState)
{
    UROPInventoryManagerComponent* InventoryManagerComponent = PlayerState ? PlayerState->GetInventoryManagerComponent() : nullptr;
    if (!InventoryManagerComponent)
    {
        return;
    }

    if (!InventoryManagerComponent->HasInventoryData())
    {
        /* 접속할 때 항상 구성하므로 정상이면 오지 않는다. 원인을 모르는 채 초기 아이템으로 덮어쓰지 않게 저장도 막는다 */
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] No inventory carried over by travel : %s, SavePlayerId[%s] -> starting items, saving disabled"),
            *PlayerState->GetPlayerName(), *PlayerState->GetSavePlayerId());
        PlayerState->SetNotifySaveDisabled(!PlayerState->GetSavePlayerId().IsEmpty());
        PlayerState->SetSavePlayerId(FString());
        InventoryManagerComponent->SetupStartingItems();
    }

    WatchChanges(PlayerState);
}

void UROPPlayerSaveComponent::SavePlayer(AROPPlayerState* PlayerState, const TCHAR* Reason)
{
    if (!PlayerState || PlayerState->GetSavePlayerId().IsEmpty())
    {
        return;
    }

    ChangedPlayers.Remove(PlayerState);

    UROPPlayerDataSubsystem* PlayerDataSubsystem = UROPPlayerDataSubsystem::Get(this);
    FROPPlayerSaveData SaveData;
    if (!PlayerDataSubsystem || !FROPPlayerSaveConverter::Capture(*PlayerState, SaveData))
    {
        UE_LOG(LogROPGame, Error, TEXT("[PlayerData] Save skipped (%s) : inventory is not ready, PlayerId[%s]"), Reason, *PlayerState->GetSavePlayerId());
        return;
    }

    const FString SavePlayerId = PlayerState->GetSavePlayerId();
    const FString ReasonText = Reason;
    UE_LOG(LogROPGame, Log, TEXT("[PlayerData] Save (%s) : PlayerId[%s], Ergo[%d]"), Reason, *SavePlayerId, SaveData.Ergo);

    PlayerDataSubsystem->SavePlayerData(SavePlayerId, SaveData, FROPOnPlayerDataSaved::CreateLambda([SavePlayerId, ReasonText](bool bSuccess)
    {
        if (bSuccess)
        {
            UE_LOG(LogROPGame, Log, TEXT("[PlayerData] Saved (%s) : PlayerId[%s]"), *ReasonText, *SavePlayerId);
        }
    }));
}

void UROPPlayerSaveComponent::SaveAllPlayers(const TCHAR* Reason)
{
    const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    if (!GameState)
    {
        return;
    }

    for (APlayerState* PlayerState : GameState->PlayerArray)
    {
        SavePlayer(Cast<AROPPlayerState>(PlayerState), Reason);
    }
}

FString UROPPlayerSaveComponent::MakeSavePlayerId(const FString& Options) const
{
    if (FROPEOSIdToken::CanVerify())
    {
        return VerifiedAccounts.FindRef(FROPEOSIdToken::GetToken(Options));
    }

    const FString PlayerName = UGameplayStatics::ParseOption(Options, TEXT("PlayerCustomName")).TrimStartAndEnd();
    return PlayerName.IsEmpty() ? FString() : TEXT("temp_") + PlayerName;
}

AROPPlayerState* UROPPlayerSaveComponent::FindConnectedPlayer(const FString& SavePlayerId, const AROPPlayerState* Excluding) const
{
    const AGameStateBase* GameState = GetWorld() ? GetWorld()->GetGameState() : nullptr;
    if (!GameState || SavePlayerId.IsEmpty())
    {
        return nullptr;
    }

    for (APlayerState* EachPlayerState : GameState->PlayerArray)
    {
        AROPPlayerState* PlayerState = Cast<AROPPlayerState>(EachPlayerState);
        if (PlayerState && PlayerState != Excluding && PlayerState->GetSavePlayerId() == SavePlayerId)
        {
            return PlayerState;
        }
    }

    return nullptr;
}

void UROPPlayerSaveComponent::WatchChanges(AROPPlayerState* PlayerState)
{
    if (!bSaveOnChange || PlayerState->GetSavePlayerId().IsEmpty())
    {
        return;
    }

    /* 구독은 PlayerState와 함께 사라진다 */
    const TWeakObjectPtr<AROPPlayerState> WeakPlayerState = PlayerState;
    auto OnEntryEvent = [this, WeakPlayerState](const FROPInventoryEntry&) { MarkChanged(WeakPlayerState); };

    UROPInventoryManagerComponent* InventoryManagerComponent = PlayerState->GetInventoryManagerComponent();
    InventoryManagerComponent->OnInventoryEntryAdded.AddWeakLambda(this, OnEntryEvent);
    InventoryManagerComponent->OnInventoryEntryRemoved.AddWeakLambda(this, OnEntryEvent);
    InventoryManagerComponent->OnInventoryEntryChanged.AddWeakLambda(this, OnEntryEvent);
    InventoryManagerComponent->OnActiveSlotChanged.AddWeakLambda(this, [this, WeakPlayerState](const FGameplayTag&, const FGameplayTag&, const FGameplayTag&)
    {
        MarkChanged(WeakPlayerState);
    });

    if (UROPGrowthManagerComponent* GrowthManagerComponent = PlayerState->GetGrowthManagerComponent())
    {
        GrowthManagerComponent->OnGrowthChanged.AddWeakLambda(this, [this, WeakPlayerState]() { MarkChanged(WeakPlayerState); });
    }

    if (UROPCurrencyManagerComponent* CurrencyManagerComponent = PlayerState->GetCurrencyManagerComponent())
    {
        CurrencyManagerComponent->OnCurrencyChanged.AddWeakLambda(this, [this, WeakPlayerState](const FGameplayTag&, int32, int32)
        {
            MarkChanged(WeakPlayerState);
        });
    }
}

void UROPPlayerSaveComponent::MarkChanged(TWeakObjectPtr<AROPPlayerState> PlayerState)
{
    /* 장착을 바꾸면 이벤트가 여러 번 온다 → 모아서 한 번만 저장 */
    constexpr float SaveDelay = 2.0f;

    UWorld* World = GetWorld();
    if (!bSaveOnChange || !World || World->bIsTearingDown || !PlayerState.IsValid())
    {
        return;
    }

    ChangedPlayers.Add(PlayerState);

    FTimerManager& TimerManager = World->GetTimerManager();
    if (!TimerManager.IsTimerActive(SaveChangedTimerHandle))
    {
        TimerManager.SetTimer(SaveChangedTimerHandle, this, &ThisClass::SaveChangedPlayers, SaveDelay, false);
    }
}

void UROPPlayerSaveComponent::SaveChangedPlayers()
{
    for (const TWeakObjectPtr<AROPPlayerState>& PlayerState : ChangedPlayers.Array())
    {
        SavePlayer(PlayerState.Get(), TEXT("Changed"));
    }
    ChangedPlayers.Reset();
}
#pragma endregion
