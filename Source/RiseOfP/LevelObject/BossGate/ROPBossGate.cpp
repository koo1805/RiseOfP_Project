// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBossGate.h"
#include <Character/Components/ROPInteractableComponent.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Components/BoxComponent.h>
#include <Components/SphereComponent.h>
#include <Components/ArrowComponent.h>
#include <GameFramework/Controller.h>
#include <GameFramework/GameStateBase.h>
#include <GameFramework/PlayerState.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <HAL/IConsoleManager.h>

#if !UE_BUILD_SHIPPING
/* 시험용 : 이 명령을 입력한 월드의 막을 전부 열거나 닫는다 (복제되지 않으므로 그 창에서만 바뀐다) */
static FAutoConsoleCommandWithWorld GROPToggleBossGateCommand(
    TEXT("ROP.Debug.ToggleBossGate"),
    TEXT("Open or close every boss gate in this world (local only, for testing)."),
    FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
    {
        if (!World)
        {
            return;
        }

        for (TActorIterator<AROPBossGate> It(World); It; ++It)
        {
            It->SetOpen(!It->IsOpen());
        }
    }));
#endif

AROPBossGate::AROPBossGate()
{
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    checkf(InteractableComponent, TEXT("[%s], Invalid InteractableComponent"), LOG_CALLINFO);
    InteractableComponent->SetupAttachment(SceneRoot);

    /* 기본 자리 : 막 앞 1 m (막의 앞쪽 = 액터 -X로 가정, BP·인스턴스에서 맞춘다) */
    StandPoint = CreateDefaultSubobject<UArrowComponent>(TEXT("StandPoint"));
    checkf(StandPoint, TEXT("[%s], Invalid StandPoint"), LOG_CALLINFO);
    StandPoint->SetupAttachment(SceneRoot);
    StandPoint->SetRelativeLocation(FVector(-100.f, 0.f, 0.f));
    StandPoint->ArrowSize = 1.5f;
    StandPoint->SetHiddenInGame(true);

    /* 기본 자리 : 막 안쪽 3.5 m, 좌우 1.3 m (안쪽 = 액터 +X로 가정, BP·인스턴스에서 맞춘다) */
    AppearPointA = CreateDefaultSubobject<UArrowComponent>(TEXT("AppearPointA"));
    checkf(AppearPointA, TEXT("[%s], Invalid AppearPointA"), LOG_CALLINFO);
    AppearPointA->SetupAttachment(SceneRoot);
    AppearPointA->SetRelativeLocation(FVector(350.f, -130.f, 0.f));
    AppearPointA->ArrowSize = 1.5f;
    AppearPointA->ArrowColor = FColor::Cyan;
    AppearPointA->SetHiddenInGame(true);

    AppearPointB = CreateDefaultSubobject<UArrowComponent>(TEXT("AppearPointB"));
    checkf(AppearPointB, TEXT("[%s], Invalid AppearPointB"), LOG_CALLINFO);
    AppearPointB->SetupAttachment(SceneRoot);
    AppearPointB->SetRelativeLocation(FVector(350.f, 130.f, 0.f));
    AppearPointB->ArrowSize = 1.5f;
    AppearPointB->ArrowColor = FColor::Cyan;
    AppearPointB->SetHiddenInGame(true);

    WalkerArrivePoint = CreateDefaultSubobject<UArrowComponent>(TEXT("WalkerArrivePoint"));
    checkf(WalkerArrivePoint, TEXT("[%s], Invalid WalkerArrivePoint"), LOG_CALLINFO);
    WalkerArrivePoint->SetupAttachment(SceneRoot);
    WalkerArrivePoint->SetRelativeLocation(FVector(220.f, 0.f, 0.f));
    WalkerArrivePoint->ArrowSize = 1.5f;
    WalkerArrivePoint->ArrowColor = FColor::Green;
    WalkerArrivePoint->SetHiddenInGame(true);

    /* 캐릭터(Pawn)와 카메라를 막는다. 트레이스·다른 물체는 지나간다.
       카메라 : 닫힌 막 뒤로 카메라가 넘어가지 않게 (통과한 뒤 막이 닫히면 바깥에 남아 있던 카메라가 안쪽으로 당겨진다. 원작도 같은 모습).
       열려 있는 동안은 충돌 자체를 끄므로(RefreshBlocker) 카메라도 지나간다 */
    Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
    checkf(Blocker, TEXT("[%s], Invalid Blocker"), LOG_CALLINFO);
    Blocker->SetupAttachment(SceneRoot);
    Blocker->SetBoxExtent(FVector(20.f, 200.f, 250.f));
    Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Blocker->SetCollisionObjectType(ECC_WorldStatic);
    Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
    Blocker->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
    Blocker->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
    Blocker->SetGenerateOverlapEvents(false);
    Blocker->SetCanEverAffectNavigation(false);

    /* 캐릭터 캡슐과 겹침만 본다 */
    GatherTrigger = CreateDefaultSubobject<USphereComponent>(TEXT("GatherTrigger"));
    checkf(GatherTrigger, TEXT("[%s], Invalid GatherTrigger"), LOG_CALLINFO);
    GatherTrigger->SetupAttachment(SceneRoot);
    GatherTrigger->SetSphereRadius(800.f);
    GatherTrigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    GatherTrigger->SetCollisionObjectType(ECC_WorldDynamic);
    GatherTrigger->SetCollisionResponseToAllChannels(ECR_Ignore);
    GatherTrigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
    GatherTrigger->SetGenerateOverlapEvents(true);
    GatherTrigger->SetCanEverAffectNavigation(false);

    PrimaryActorTick.bCanEverTick = false;
}

void AROPBossGate::BeginPlay()
{
    Super::BeginPlay();

    /* 처음부터 열려 있게 배치한 막 */
    RefreshBlocker();

    GatherTrigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleGatherBeginOverlap);
    GatherTrigger->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleGatherEndOverlap);

    /* 이미 범위 안에 있는 플레이어 */
    TArray<AActor*> OverlappingActors;
    GatherTrigger->GetOverlappingActors(OverlappingActors, AROPPlayerCharacter::StaticClass());
    for (AActor* OverlappingActor : OverlappingActors)
    {
        BindGatheredPlayer(OverlappingActor);
    }

    /* 클라이언트는 GameState가 나중에 복제될 수 있다 → 정해지면 구독 (이미 있으면 직접 처리) */
    if (UWorld* World = GetWorld())
    {
        GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &ThisClass::BindInGameGameState);
        BindInGameGameState(World->GetGameState());
    }
}

void AROPBossGate::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UWorld* World = GetWorld())
    {
        World->GameStateSetEvent.Remove(GameStateSetHandle);
    }
    GameStateSetHandle.Reset();

    UnbindAllGatheredPlayers();
    UnbindInGameGameState();

    Super::EndPlay(EndPlayReason);
}

#pragma region [IROPInteractableInterface]
FGameplayTag AROPBossGate::GetInteractionEventTag(const AActor* Interactor) const
{
    /* 열려 있는 막은 상호작용 대상이 아니다 */
    if (bOpen)
    {
        return FGameplayTag::EmptyTag;
    }

    switch (CheckEntry())
    {
    case EROPBossGateEntryCheck::Ready:
        return ROPGameplayTags::Event_Interact_BossGate;

    /* 탐험 단계가 아니거나 이미 입장 중이면 상호작용할 수 없다 */
    case EROPBossGateEntryCheck::NotExploring:
    case EROPBossGateEntryCheck::EntryInProgress:
        return FGameplayTag::EmptyTag;

    /* 전원이 모이지 않았다 : 안내 문구만 (이 태그를 받는 Ability가 없어 눌러도 아무 일이 없다) */
    default:
        return ROPGameplayTags::Event_Interact_BossGateNotReady;
    }
}

FVector AROPBossGate::GetInteractionLocation() const
{
    return InteractableComponent->GetComponentLocation();
}

float AROPBossGate::GetInteractionRadius() const
{
    return InteractableComponent->GetScaledSphereRadius();
}
#pragma endregion

#pragma region [Member Functions]
FTransform AROPBossGate::GetStandTransform() const
{
    return StandPoint->GetComponentTransform();
}

TArray<USceneComponent*> AROPBossGate::GetAppearPoints() const
{
    return { AppearPointA.Get(), AppearPointB.Get() };
}

TArray<USceneComponent*> AROPBossGate::GetResetPoints() const
{
    return { WalkerArrivePoint.Get(), AppearPointA.Get(), AppearPointB.Get() };
}

void AROPBossGate::SetOpen(bool bNewOpen)
{
    if (bOpen == bNewOpen)
    {
        return;
    }

    bOpen = bNewOpen;

    RefreshBlocker();

    /* 트리거 안에 서 있던 상호작용자가 대상을 다시 고르게 한다 */
    InteractableComponent->NotifyInteractionStateChanged();

    if (bOpen)
    {
        K2_OnGateOpened();
    }
    else
    {
        K2_OnGateClosed();
    }
}

void AROPBossGate::RefreshBlocker()
{
    Blocker->SetCollisionEnabled(bOpen ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
}

void AROPBossGate::NotifyInteracted(AController* Interactor)
{
    if (!HasAuthority())
    {
        return;
    }

    OnInteracted.Broadcast(this, Interactor);
}

void AROPBossGate::NotifyEntryStageReached(EROPBossEntryStage Stage)
{
    if (!HasAuthority())
    {
        return;
    }

    OnEntryStageReached.Broadcast(this, Stage);
}

void AROPBossGate::NotifyEntryFinished(AActor* Participant, bool bCancelled)
{
    if (!HasAuthority())
    {
        return;
    }

    OnEntryFinished.Broadcast(this, Participant, bCancelled);
}

EROPBossGateEntryCheck AROPBossGate::CheckEntry() const
{
    const AROPGSInGame* InGameGS = BoundInGameGameState.Get();
    if (!InGameGS || InGameGS->GetInGamePhase() != EROPInGamePhase::Exploring)
    {
        return EROPBossGateEntryCheck::NotExploring;
    }

    if (InGameGS->GetBossEntry().IsValid())
    {
        return EROPBossGateEntryCheck::EntryInProgress;
    }

    /* 클라이언트(안내 문구용) : PlayerState의 폰 포인터는 늦게 복제될 수 있고 그 순간을 알리는 이벤트가 없다
       → 폰 포인터를 거치지 않고, 모임 범위와 겹친 플레이어 캐릭터 수를 접속 인원과 비교한다 (겹침·태그 이벤트만으로 갱신된다).
       실제 입장 가능 여부는 서버가 아래 방식으로 다시 확인한다 */
    if (!HasAuthority())
    {
        int32 NumClientPlayers = 0;
        for (const APlayerState* PlayerState : InGameGS->PlayerArray)
        {
            if (PlayerState && !PlayerState->IsInactive() && !PlayerState->IsOnlyASpectator())
            {
                ++NumClientPlayers;
            }
        }

        if (NumClientPlayers <= 0)
        {
            return EROPBossGateEntryCheck::PlayerMissing;
        }

        TArray<AActor*> GatheredActors;
        GatherTrigger->GetOverlappingActors(GatheredActors, AROPPlayerCharacter::StaticClass());

        int32 NumGathered = 0;
        for (const AActor* GatheredActor : GatheredActors)
        {
            if (UROPGameplayFunctionLibrary::IsDownedOrDead(GatheredActor))
            {
                return EROPBossGateEntryCheck::PlayerDown;
            }

            ++NumGathered;
        }

        return NumGathered >= NumClientPlayers ? EROPBossGateEntryCheck::Ready : EROPBossGateEntryCheck::NotGathered;
    }

    /* 서버 : 접속한 플레이어마다 캐릭터가 있고, 쓰러지지 않았고, 모임 범위와 겹쳐 있는지 */
    int32 NumPlayers = 0;
    EROPBossGateEntryCheck Result = EROPBossGateEntryCheck::Ready;
    for (const APlayerState* PlayerState : InGameGS->PlayerArray)
    {
        if (!PlayerState || PlayerState->IsInactive() || PlayerState->IsOnlyASpectator())
        {
            continue;
        }

        ++NumPlayers;

        const APawn* Pawn = PlayerState->GetPawn();
        if (!Pawn)
        {
            return EROPBossGateEntryCheck::PlayerMissing;
        }

        if (UROPGameplayFunctionLibrary::IsDownedOrDead(Pawn))
        {
            Result = EROPBossGateEntryCheck::PlayerDown;
        }
        /* 겹침 이벤트와 같은 기준이라 안내가 바뀌는 순간과 판정이 어긋나지 않는다 */
        else if (Result == EROPBossGateEntryCheck::Ready && !GatherTrigger->IsOverlappingActor(Pawn))
        {
            Result = EROPBossGateEntryCheck::NotGathered;
        }
    }

    return NumPlayers > 0 ? Result : EROPBossGateEntryCheck::PlayerMissing;
}

const TCHAR* AROPBossGate::EntryCheckToString(EROPBossGateEntryCheck Check)
{
    switch (Check)
    {
    case EROPBossGateEntryCheck::Ready:             return TEXT("Ready");
    case EROPBossGateEntryCheck::NotExploring:      return TEXT("NotExploring");
    case EROPBossGateEntryCheck::EntryInProgress:   return TEXT("EntryInProgress");
    case EROPBossGateEntryCheck::PlayerMissing:     return TEXT("PlayerMissing");
    case EROPBossGateEntryCheck::PlayerDown:        return TEXT("PlayerDown");
    case EROPBossGateEntryCheck::NotGathered:       return TEXT("NotGathered");
    default:                                        return TEXT("Unknown");
    }
}

void AROPBossGate::BindInGameGameState(AGameStateBase* GameState)
{
    AROPGSInGame* InGameGS = Cast<AROPGSInGame>(GameState);
    if (BoundInGameGameState.Get() == InGameGS)
    {
        return;
    }

    UnbindInGameGameState();

    if (InGameGS)
    {
        BoundInGameGameState = InGameGS;
        InGameGS->OnInGamePhaseChanged.AddDynamic(this, &ThisClass::HandleInGamePhaseChanged);
        BossEntryChangedHandle = InGameGS->OnBossEntryChanged.AddUObject(this, &ThisClass::HandleBossEntryChanged);
        PlayerStateAddedHandle = InGameGS->OnPlayerStateAdded.AddUObject(this, &ThisClass::HandlePlayerStateListChanged);
        PlayerStateRemovedHandle = InGameGS->OnPlayerStateRemoved.AddUObject(this, &ThisClass::HandlePlayerStateListChanged);

        RefreshGateState();
    }
}

void AROPBossGate::UnbindInGameGameState()
{
    if (AROPGSInGame* InGameGS = BoundInGameGameState.Get())
    {
        InGameGS->OnInGamePhaseChanged.RemoveDynamic(this, &ThisClass::HandleInGamePhaseChanged);
        InGameGS->OnBossEntryChanged.Remove(BossEntryChangedHandle);
        InGameGS->OnPlayerStateAdded.Remove(PlayerStateAddedHandle);
        InGameGS->OnPlayerStateRemoved.Remove(PlayerStateRemovedHandle);
    }

    BossEntryChangedHandle.Reset();
    PlayerStateAddedHandle.Reset();
    PlayerStateRemovedHandle.Reset();
    BoundInGameGameState.Reset();
}

void AROPBossGate::HandleInGamePhaseChanged(EROPInGamePhase NewPhase, EROPInGamePhase OldPhase)
{
    RefreshGateState();
}

void AROPBossGate::HandleBossEntryChanged()
{
    RefreshGateState();
}

void AROPBossGate::HandlePlayerStateListChanged(APlayerState* PlayerState)
{
    UpdateReady();
}

void AROPBossGate::RefreshGateState()
{
    /* 이 막의 입장이 WallOpen 단계인 동안만 열려 있다 : 손이 닿으면 열리고, 안쪽에 들어서거나 입장이 끝나면 닫힌다
       (SetOpen이 상호작용 안내도 갱신한다) */
    const AROPGSInGame* InGameGS = BoundInGameGameState.Get();
    const bool bWasOpen = bOpen;
    SetOpen(IsEntryGate() && InGameGS->GetBossEntry().Stage == EROPBossEntryStage::WallOpen);

    /* 열림 상태는 그대로인데 돌려줄 상호작용 이벤트만 달라졌을 수 있다 (단계 변경, 다른 막의 입장 등) */
    bLastReady = CheckEntry() == EROPBossGateEntryCheck::Ready;
    if (bWasOpen == bOpen)
    {
        InteractableComponent->NotifyInteractionStateChanged();
    }
}

bool AROPBossGate::IsEntryGate() const
{
    const AROPGSInGame* InGameGS = BoundInGameGameState.Get();
    return InGameGS && InGameGS->GetBossEntry().Gate == this;
}

void AROPBossGate::HandleGatherBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    /* 플레이어 캐릭터의 루트 캡슐만 센다 (무기·보조 콜리전 제외) */
    if (!OtherActor || !OtherActor->IsA<AROPPlayerCharacter>() || OtherComp != OtherActor->GetRootComponent())
    {
        return;
    }

    BindGatheredPlayer(OtherActor);
    UpdateReady();
}

void AROPBossGate::HandleGatherEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
    if (!OtherActor || !OtherActor->IsA<AROPPlayerCharacter>() || OtherComp != OtherActor->GetRootComponent())
    {
        return;
    }

    UnbindGatheredPlayer(OtherActor);
    UpdateReady();
}

void AROPBossGate::BindGatheredPlayer(AActor* PlayerActor)
{
    /* 안내 문구는 화면이 있는 머신에서만 쓴다 (서버는 상호작용을 받을 때 CheckEntry로 직접 확인한다) */
    if (!PlayerActor || GetNetMode() == NM_DedicatedServer || GatheredPlayerBindings.Contains(PlayerActor))
    {
        return;
    }

    /* 플레이어의 ASC는 PlayerState에 있다. 클라이언트에서 아직 복제 전이면 구독하지 못한다
       (그 플레이어가 범위 안에서 쓰러질 때 안내가 바로 안 바뀔 뿐, 서버가 다시 판정한다) */
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PlayerActor);
    if (!ASC)
    {
        return;
    }

    FGatheredPlayerBinding& Binding = GatheredPlayerBindings.Add(PlayerActor);
    Binding.AbilitySystemComponent = ASC;
    Binding.DownedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::HandleGatheredPlayerTagChanged);
    Binding.DeadHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::HandleGatheredPlayerTagChanged);
}

void AROPBossGate::UnbindGatheredPlayer(AActor* PlayerActor)
{
    FGatheredPlayerBinding Binding;
    if (!GatheredPlayerBindings.RemoveAndCopyValue(PlayerActor, Binding))
    {
        return;
    }

    if (UAbilitySystemComponent* ASC = Binding.AbilitySystemComponent.Get())
    {
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved).Remove(Binding.DownedHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(Binding.DeadHandle);
    }
}

void AROPBossGate::UnbindAllGatheredPlayers()
{
    for (const TPair<TWeakObjectPtr<AActor>, FGatheredPlayerBinding>& Pair : GatheredPlayerBindings)
    {
        if (UAbilitySystemComponent* ASC = Pair.Value.AbilitySystemComponent.Get())
        {
            ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Downed, EGameplayTagEventType::NewOrRemoved).Remove(Pair.Value.DownedHandle);
            ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(Pair.Value.DeadHandle);
        }
    }

    GatheredPlayerBindings.Reset();
}

void AROPBossGate::HandleGatheredPlayerTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    UpdateReady();
}

void AROPBossGate::UpdateReady()
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    const EROPBossGateEntryCheck Check = CheckEntry();
    const bool bReady = Check == EROPBossGateEntryCheck::Ready;
    if (bReady == bLastReady)
    {
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("Boss gate ready changed : Gate[%s] Check[%s]"), *GetName(), EntryCheckToString(Check));

    bLastReady = bReady;
    InteractableComponent->NotifyInteractionStateChanged();
}
#pragma endregion
