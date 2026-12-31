// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPStargazer.h"
#include <Character/Components/ROPInteractableComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Game/State/Lobby/ROPGSLobby.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerState.h>
#include <Engine/World.h>
#include <DrawDebugHelpers.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>

AROPStargazer::AROPStargazer()
{
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    checkf(InteractableComponent, TEXT("[%s], Invalid InteractableComponent"), LOG_CALLINFO);
    InteractableComponent->SetupAttachment(SceneRoot);

    /* 출발 준비 중에만 켠다 (고리 임시 표시) */
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
}

void AROPStargazer::BeginPlay()
{
    Super::BeginPlay();

    /* 클라이언트는 GameState가 나중에 복제될 수 있다 → 정해지면 구독 (이미 있으면 직접 처리) */
    if (UWorld* World = GetWorld())
    {
        GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &ThisClass::BindLobbyGameState);
        BindLobbyGameState(World->GetGameState());
    }
}

void AROPStargazer::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GameStateSetEvent.Remove(GameStateSetHandle);
    }
    GameStateSetHandle.Reset();

    UnbindLobbyGameState();

    if (DepartureRingComponent)
    {
        DepartureRingComponent->DestroyComponent();
        DepartureRingComponent = nullptr;
    }

    Super::EndPlay(EndPlayReason);
}

void AROPStargazer::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

#if !UE_BUILD_SHIPPING
    /* 고리 연출이 생기기 전의 임시 표시 */
    if (bDrawDepartureRing && GetNetMode() != NM_DedicatedServer)
    {
        const AROPGSLobby* LobbyGS = BoundLobbyGameState.Get();
        const bool bCountingDown = LobbyGS && LobbyGS->GetLobbyPhase() == EROPLobbyPhase::AllReady;
        DrawDebugCircle(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 10.f), DepartureRingRadius, 64,
            bCountingDown ? FColor::Green : FColor::Cyan, false, -1.f, 0, 4.f, FVector::ForwardVector, FVector::RightVector, false);
    }
#endif
}

#pragma region [IROPInteractableInterface]
FGameplayTag AROPStargazer::GetInteractionEventTag(const AActor* Interactor) const
{
    if (!bUsable)
    {
        return FGameplayTag::EmptyTag;
    }

    /* 호텔 로비 : 출발 준비·이동 중에는 평소처럼 쓸 수 없다 */
    if (const AROPGSLobby* LobbyGS = BoundLobbyGameState.Get())
    {
        if (LobbyGS->GetLobbyPhase() == EROPLobbyPhase::Departing || LobbyGS->GetLobbyPhase() == EROPLobbyPhase::Traveling)
        {
            return FGameplayTag::EmptyTag;
        }

        const FROPLobbyDeparture& Departure = LobbyGS->GetDeparture();
        if (Departure.IsValid())
        {
            /* 출발을 시작한 플레이어만, 그 출발의 별바라기를 다시 써서 취소할 수 있다 */
            const APawn* InteractorPawn = Cast<APawn>(Interactor);
            const bool bInitiator = InteractorPawn && InteractorPawn->GetPlayerState() == Departure.Initiator.Get();
            return (bInitiator && Departure.Stargazer.Get() == this) ? ROPGameplayTags::Event_Interact_Stargazer_CancelDeparture : FGameplayTag::EmptyTag;
        }
    }

    return ROPGameplayTags::Event_Interact_Stargazer;
}

FVector AROPStargazer::GetInteractionLocation() const
{
    return GetActorTransform().TransformPosition(InteractionLocationOffset);
}

float AROPStargazer::GetInteractionRadius() const
{
    return InteractableComponent->GetScaledSphereRadius();
}
#pragma endregion

#pragma region [Member Functions]
void AROPStargazer::SetUsable(bool bNewUsable)
{
    if (bUsable == bNewUsable)
    {
        return;
    }

    bUsable = bNewUsable;

    /* 트리거 안에 서 있던 상호작용자가 대상을 다시 고르게 한다 */
    InteractableComponent->NotifyInteractionStateChanged();
}

void AROPStargazer::NotifyUsedLocally(AActor* User)
{
    ROP_LOG(LogROPGame, Log, TEXT("Stargazer used : Stargazer[%s] User[%s]"), *GetName(), *GetNameSafe(User));

    OnStargazerUsed.Broadcast(this, User);
}

void AROPStargazer::NotifyMenuEntryChosenLocally(AActor* User, const FGameplayTag& ActionTag)
{
    ROP_LOG(LogROPGame, Log, TEXT("Stargazer menu entry chosen : Stargazer[%s] User[%s] Action[%s]"), *GetName(), *GetNameSafe(User), *ActionTag.ToString());

    OnMenuEntryChosen.Broadcast(this, User, ActionTag);
}

void AROPStargazer::BindLobbyGameState(AGameStateBase* GameState)
{
    AROPGSLobby* LobbyGS = Cast<AROPGSLobby>(GameState);
    if (BoundLobbyGameState.Get() == LobbyGS)
    {
        return;
    }

    UnbindLobbyGameState();

    if (LobbyGS)
    {
        BoundLobbyGameState = LobbyGS;
        DepartureChangedHandle = LobbyGS->OnDepartureChanged.AddUObject(this, &ThisClass::HandleDepartureChanged);
        LobbyGS->OnLobbyPhaseChanged.AddDynamic(this, &ThisClass::HandleLobbyPhaseChanged);
    }

    RefreshDepartureState();
}

void AROPStargazer::UnbindLobbyGameState()
{
    if (AROPGSLobby* LobbyGS = BoundLobbyGameState.Get())
    {
        LobbyGS->OnDepartureChanged.Remove(DepartureChangedHandle);
        LobbyGS->OnLobbyPhaseChanged.RemoveDynamic(this, &ThisClass::HandleLobbyPhaseChanged);
    }
    DepartureChangedHandle.Reset();
    BoundLobbyGameState.Reset();
}

void AROPStargazer::HandleDepartureChanged()
{
    RefreshDepartureState();
}

void AROPStargazer::RefreshDepartureState()
{
    /* 돌려주는 상호작용 이벤트가 달라졌을 수 있다 → 트리거 안에 서 있던 상호작용자가 대상을 다시 고르게 한다 */
    InteractableComponent->NotifyInteractionStateChanged();

    RefreshDepartureRingEffect();

    /* Tick은 판정 범위를 선으로 그릴 때만 쓴다 */
    SetActorTickEnabled(bDrawDepartureRing && IsDepartureStargazer());
}

void AROPStargazer::RefreshDepartureRingEffect()
{
    const bool bShouldShow = DepartureRingEffect && IsDepartureStargazer() && GetNetMode() != NM_DedicatedServer;    if (!bShouldShow)
    {
        /* 새로 뿜는 것만 멈춘다 (떠 있던 입자는 수명대로 사라지고, 다 사라지면 컴포넌트가 스스로 없어진다) */
        if (DepartureRingComponent)
        {
            DepartureRingComponent->Deactivate();
            DepartureRingComponent = nullptr;
        }
        return;
    }

    if (!DepartureRingComponent)
    {
        DepartureRingComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(DepartureRingEffect, SceneRoot, NAME_None,
            DepartureRingOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, true);
    }

    if (DepartureRingComponent)
    {
        const AROPGSLobby* LobbyGS = BoundLobbyGameState.Get();
        const bool bCountingDown = LobbyGS && LobbyGS->GetLobbyPhase() == EROPLobbyPhase::AllReady;

        DepartureRingComponent->SetVariableFloat(TEXT("Radius"), DepartureRingRadius);
        DepartureRingComponent->SetVariableFloat(TEXT("Ready"), bCountingDown ? 1.f : 0.f);
    }
}

bool AROPStargazer::IsDepartureStargazer() const
{
    const AROPGSLobby* LobbyGS = BoundLobbyGameState.Get();
    if (!LobbyGS)
    {
        return false;
    }

    const EROPLobbyPhase Phase = LobbyGS->GetLobbyPhase();
    const bool bDeparting = Phase == EROPLobbyPhase::Assembling || Phase == EROPLobbyPhase::AllReady;
    return bDeparting && LobbyGS->GetDeparture().Stargazer.Get() == this;
}

void AROPStargazer::HandleLobbyPhaseChanged(EROPLobbyPhase NewPhase, EROPLobbyPhase OldPhase)
{
    RefreshDepartureState();
}
#pragma endregion
