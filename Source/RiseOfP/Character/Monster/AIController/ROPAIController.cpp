// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAIController.h"
#include <BehaviorTree/BehaviorTree.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <Perception/AIPerceptionComponent.h>

#include <Character/ROPCharacterBase.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Perception/AISenseConfig_Sight.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GameFramework/CharacterMovementComponent.h>
#include <NavigationSystem.h>
#include <TimerManager.h>
#include <Engine/World.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Character/Components/ROPMoveMontageComponent.h>

AROPAIController::AROPAIController()
{
    /* 퍼셉션은 컨트롤러가 등록될 때(빙의 전) 이미 있는 캐릭터를 이 팀 기준으로 거른다.
       나중에 정하면 그때까지 팀이 없어서, 게임 도중에 스폰된 몬스터가 다른 몬스터를 적으로 감지한다 */
    SetGenericTeamId(static_cast<uint8>(TeamId::Monster));

    PerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
    SetPerceptionComponent(*PerceptionComp);

    // 시야 센싱으로 설정
    UAISenseConfig_Sight* SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
    checkf(SightConfig, TEXT("[%s] SightConfig is nullptr."), LOG_CALLINFO);

    SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
    PerceptionComp->ConfigureSense(*SightConfig);
    PerceptionComp->SetDominantSense(SightConfig->GetSenseImplementation());
}

void AROPAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    RunAI();
    /* 블랙보드에 전멸되었다는 표시 전달. */
    if (AROPGSInGame* GS = GetWorld()->GetGameState<AROPGSInGame>())
    {
        GS->OnInGamePhaseChanged.AddUniqueDynamic(
            this, &ThisClass::OnInGamePhaseChanged);
    }
    BindReactionTags(InPawn);
}

void AROPAIController::OnUnPossess()
{
    UnbindReactionTags();
    StopAI();
    
    if (AROPGSInGame* GS = GetWorld()->GetGameState<AROPGSInGame>())
    {
        GS->OnInGamePhaseChanged.RemoveDynamic(
            this, &ThisClass::OnInGamePhaseChanged);
    }

    CandidateCharacter.Reset();
    ForcedCandidates.Reset();
    Super::OnUnPossess();
}

UBehaviorTree* AROPAIController::FindBehaviorTree() const
{
    if (const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(GetPawn()))
    {
        if (UBehaviorTree* MonsterTree = Monster->GetBehaviorTree())
        {
            return MonsterTree;
        }
    }
    return DefaultBTAsset;
}

void AROPAIController::RunAI()
{
    UBehaviorTree* TreeToRun = FindBehaviorTree();
    if (!TreeToRun)
    {
        ROP_LOG(LogROPCharacter, Warning, TEXT("[%s] BehaviorTree가 지정되지 않음."), *GetNameSafe(GetPawn()));
        return;
    }

    // 트리를 시작하기 전에 블랙보드를 먼저 준비하고 몬스터의 시작 행동을 넣는다
    // (트리가 시작되면 루트 데코레이터가 바로 평가되므로 그 전에 값이 있어야 한다).
    // RunBehaviorTree는 같은 블랙보드 에셋이면 이 컴포넌트를 그대로 쓴다.
    if (TreeToRun->BlackboardAsset)
    {
        UBlackboardComponent* BlackboardComp = nullptr;
        UseBlackboard(TreeToRun->BlackboardAsset, BlackboardComp);
        WriteInitialBehavior();
    }

    const bool bRunResult = RunBehaviorTree(TreeToRun);
    ensureAlways(bRunResult);

    // 플레이어 감지 델리게이트 추가 (RunAI를 다시 불러도 중복 연결되지 않게)
    PerceptionComp->OnPerceptionUpdated.AddUniqueDynamic(this, &AROPAIController::PerceptionUpdated);
}

void AROPAIController::StopAI()
{
    UBehaviorTreeComponent* BTComponent = Cast<UBehaviorTreeComponent>(BrainComponent);
    if (BTComponent)
    {
        BTComponent->StopTree();
    }
}

void AROPAIController::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    UpdateNavReturn(DeltaTime);
}

void AROPAIController::UpdateNavReturn(float DeltaTime)
{
    constexpr float CheckInterval = 0.25f;      // 내비 검사 간격
    constexpr float StrandedDelay = 0.5f;       // 이만큼 멈춰 있으면 되돌림
    constexpr float MaxReturnTime = 3.f;        // 못 나오면 포기하고 다시 검사
    constexpr float StrandedTolerance = 30.f;   // 이보다 많이 벗어나야 내비 밖
    constexpr float ArriveTolerance = 5.f;
    constexpr float ReturnInputScale = 0.5f;    // 걷는 속도 배율

    if (!CanReturnToNav())
    {
        bReturningToNav = false;
        NavStrandedTime = 0.f;
        return;
    }

    if (bReturningToNav)
    {
        NavReturnTime += DeltaTime;

        FVector Unused;
        const bool bArrived = !FindNavReturnLocation(ArriveTolerance, Unused);
        if (bArrived || NavReturnTime >= MaxReturnTime)
        {
            UE_LOG(LogROPCharacter, Log, TEXT("Nav return [%s] : %s (%.2fs)"), *GetNameSafe(GetPawn()), bArrived ? TEXT("back on nav") : TEXT("gave up"), NavReturnTime);
            bReturningToNav = false;
            NavStrandedTime = 0.f;
            return;
        }

        GetPawn()->AddMovementInput((NavReturnLocation - GetPawn()->GetActorLocation()).GetSafeNormal2D(), ReturnInputScale);
        return;
    }

    /* 걷고 있으면 막힌 것이 아니다 */
    constexpr float StoppedSpeed = 10.f;
    if (GetPawn()->GetVelocity().SizeSquared2D() > FMath::Square(StoppedSpeed))
    {
        NavStrandedTime = 0.f;
        return;
    }

    NavCheckCooldown -= DeltaTime;
    if (NavCheckCooldown > 0.f)
    {
        return;
    }
    NavCheckCooldown = CheckInterval;

    if (!FindNavReturnLocation(StrandedTolerance, NavReturnLocation))
    {
        NavStrandedTime = 0.f;
        return;
    }

    NavStrandedTime += CheckInterval;
    if (NavStrandedTime >= StrandedDelay)
    {
        bReturningToNav = true;
        NavReturnTime = 0.f;
        UE_LOG(LogROPCharacter, Log, TEXT("Nav return [%s] : off nav at %s -> %s"), *GetNameSafe(GetPawn()),
            *GetPawn()->GetActorLocation().ToCompactString(), *NavReturnLocation.ToCompactString());
    }
}

bool AROPAIController::CanReturnToNav() const
{
    const AROPCharacterBase* PawnCharacter = Cast<AROPCharacterBase>(GetPawn());
    if (!PawnCharacter || bTreeSuspendedByReaction || PawnCharacter->IsDownedOrDead() || PawnCharacter->IsPlayingRootMotion())
    {
        return false;
    }

    const UCharacterMovementComponent* Movement = PawnCharacter->GetCharacterMovement();
    const UBlackboardComponent* BB = GetBlackboardComponent();
    return Movement && Movement->IsMovingOnGround() && BB && IsValid(BB->GetValueAsObject(BBKey::TargetActorKey));
}

bool AROPAIController::FindNavReturnLocation(float Tolerance, FVector& OutLocation) const
{
    UNavigationSystemV1* NavSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    if (!NavSystem || !GetPawn())
    {
        return false;
    }

    /* 찾는 범위 : 옆으로 3m, 위아래 1.5m (다른 층을 잡지 않게) */
    const FVector FeetLocation = GetPawn()->GetNavAgentLocation();
    FNavLocation NavLocation;
    if (!NavSystem->ProjectPointToNavigation(FeetLocation, NavLocation, FVector(300.0, 300.0, 150.0), &GetPawn()->GetNavAgentPropertiesRef()))
    {
        return false;
    }

    OutLocation = NavLocation.Location;
    return FVector::DistSquared2D(FeetLocation, NavLocation.Location) > FMath::Square(Tolerance);
}

void AROPAIController::BindReactionTags(APawn* InPawn)
{
    UnbindReactionTags();

    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InPawn);
    if (nullptr == ASC)
    {
        return;
    }

    ReactionAbilitySystemComponent = ASC;
    FallingTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Falling, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleReactionTagChanged);
    LandingTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Landing, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleReactionTagChanged);
    HitTagChangedHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Hit, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleReactionTagChanged);

    /* 빙의한 시점에 이미 떨어지는 중일 수 있다 */
    RefreshReactionSuspend();
}

void AROPAIController::UnbindReactionTags()
{
    if (UAbilitySystemComponent* ASC = ReactionAbilitySystemComponent.Get())
    {
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Falling, EGameplayTagEventType::NewOrRemoved).Remove(FallingTagChangedHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Landing, EGameplayTagEventType::NewOrRemoved).Remove(LandingTagChangedHandle);
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Reaction_Hit, EGameplayTagEventType::NewOrRemoved).Remove(HitTagChangedHandle);
    }

    ReactionAbilitySystemComponent.Reset();
    FallingTagChangedHandle.Reset();
    LandingTagChangedHandle.Reset();
    HitTagChangedHandle.Reset();
    bTreeSuspendedByReaction = false;
}

void AROPAIController::HandleReactionTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    if (NewCount > 0)
    {
        /* 붙는 순간 바로 멈춘다 (어빌리티가 낙하·착지 몽타주를 재생하기 전에 이동 몽타주를 끊어 둔다) */
        RefreshReactionSuspend();
        return;
    }

    /* 빠질 때는 다음 틱에 판단한다 : 낙하가 끝나는 이동에서 착지가 바로 시작되면 두 태그가 한 프레임 안에서 바뀐다.
       그 사이에 트리를 다시 돌렸다 멈추지 않게 한다 */
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
        {
            RefreshReactionSuspend();
        }));
    }
}

void AROPAIController::RefreshReactionSuspend()
{
    const UAbilitySystemComponent* ASC = ReactionAbilitySystemComponent.Get();
    if (nullptr == ASC)
    {
        return;
    }

    static const IConsoleVariable* FallingCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Falling"));
    const bool bLog = FallingCVar && FallingCVar->GetInt() != 0;

    const bool bReacting = ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Falling)
        || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Landing) || ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Hit);

    UBehaviorTreeComponent* BTComponent = Cast<UBehaviorTreeComponent>(BrainComponent);

    if (bReacting)
    {
        /* 이미 이 이유로 멈췄거나, 다른 이유(사망 등)로 멈춰 있는 트리는 건드리지 않는다 */
        if (bTreeSuspendedByReaction || nullptr == BTComponent || !BTComponent->IsRunning())
        {
            return;
        }

        /* 하던 이동과 이동·턴 몽타주를 끊고 트리를 멈춘다 */
        StopMovement();
        if (const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(GetPawn()))
        {
            if (UROPMoveMontageComponent* MoveMontageComponent = Monster->GetMoveMontageComponent())
            {
                MoveMontageComponent->StopMoveMontage();
                MoveMontageComponent->StopTurnMontage();
            }
        }

        BTComponent->StopLogic(TEXT("Falling"));
        bTreeSuspendedByReaction = true;

        if (bLog)
        {
            UE_LOG(LogROPCharacter, Log, TEXT("Falling [%s] | AI tree SUSPEND"), *GetNameSafe(GetPawn()));
        }

        return;
    }

    if (!bTreeSuspendedByReaction)
    {
        return;
    }
    bTreeSuspendedByReaction = false;

    /* 떨어져 죽었으면 다시 돌리지 않는다 (사망 Ability가 트리를 멈춘 상태 그대로 둔다) */
    const AROPCharacterBase* PawnCharacter = Cast<AROPCharacterBase>(GetPawn());
    const bool bCanResume = PawnCharacter && !PawnCharacter->IsDownedOrDead() && BTComponent;
    if (bCanResume)
    {
        BTComponent->RestartLogic();
    }

    if (bLog)
    {
        UE_LOG(LogROPCharacter, Log, TEXT("Falling [%s] | AI tree %s"), *GetNameSafe(GetPawn()), bCanResume ? TEXT("RESUME") : TEXT("NOT RESUMED (downed or dead)"));
    }
}

void AROPAIController::OnInGamePhaseChanged(
    EROPInGamePhase NewPhase,
    EROPInGamePhase OldPhase)
{
    if (UBlackboardComponent* BB = GetBlackboardComponent())
    {
        BB->SetValueAsBool(
            BBKey::IsPartyWipedKey,
            NewPhase == EROPInGamePhase::Wiped);
    }
}

void AROPAIController::PerceptionUpdated(const TArray<AActor*>& Actors)
{
    // 감지 상태가 바뀔 때마다(보임·놓침 모두) 후보 목록을 다시 만든다.
    RefreshCandidates();
}

void AROPAIController::SetForcedCandidates(const TArray<AROPCharacterBase*>& InCandidates)
{
    ForcedCandidates.Reset();
    for (AROPCharacterBase* Candidate : InCandidates)
    {
        if (IsValid(Candidate))
        {
            ForcedCandidates.AddUnique(Candidate);
        }
    }

    RefreshCandidates();
}

void AROPAIController::AlertTo(AROPCharacterBase* Target, float AlertDuration)
{
    SetForcedCandidates({ Target });

    FTimerHandle AlertTimerHandle;
    GetWorldTimerManager().SetTimer(AlertTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
    {
        SetForcedCandidates({});
    }), AlertDuration, false);
}

void AROPAIController::RefreshCandidates()
{
    // 지금 감지 중인 플레이어
    TArray<AActor*> PerceivedActors;
    PerceptionComp->GetCurrentlyPerceivedActors(nullptr, PerceivedActors);

    CandidateCharacter.Reset();
    for (AActor* Actor : PerceivedActors)
    {
        AROPCharacterBase* TargetCharacter = Cast<AROPCharacterBase>(Actor);
        if (IsValid(TargetCharacter))
        {
            CandidateCharacter.AddUnique(TargetCharacter);
        }
    }

    // 항상 후보로 보는 대상 (사라진 대상은 건너뛴다)
    for (const TWeakObjectPtr<AROPCharacterBase>& Forced : ForcedCandidates)
    {
        if (AROPCharacterBase* ForcedCharacter = Forced.Get())
        {
            CandidateCharacter.AddUnique(ForcedCharacter);
        }
    }
}

void AROPAIController::WriteInitialBehavior()
{
    UBlackboardComponent* BlackboardComp = GetBlackboardComponent();
    if (!BlackboardComp || InitialBehaviorKeyName.IsNone()
        || BlackboardComp->GetKeyID(InitialBehaviorKeyName) == FBlackboard::InvalidKey)
    {
        // 이 트리의 블랙보드에 키가 없으면 시작 행동을 쓰지 않는 트리
        return;
    }

    const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(GetPawn());
    const EROPMonsterInitialBehavior Behavior = Monster ? Monster->GetInitialBehavior() : EROPMonsterInitialBehavior::None;
    BlackboardComp->SetValueAsEnum(InitialBehaviorKeyName, static_cast<uint8>(Behavior));

    /* 스폰 위치 저장 */
    if (BlackboardComp->GetKeyID(BBKey::HomeLocationKey) == FBlackboard::InvalidKey)
    {
        return;
    }

    BlackboardComp->SetValueAsVector(BBKey::HomeLocationKey, Monster->GetActorLocation());
}
