// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPBossEncounterComponent.h"
#include <EngineUtils.h>
#include <Engine/World.h>
#include <TimerManager.h>
#include <GameFramework/Controller.h>
#include <Components/CapsuleComponent.h>
#include <MotionWarpingComponent.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <LevelObject/Boss/ROPBossSpawnPoint.h>
#include <Game/State/InGame/ROPGSInGame.h>
#include <Sound/ROPSoundSubsystem.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Data/MonsterSkill/ROPMonsterSkillData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <GlobalDefines/ROPLogDefines.h>

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPBossEncounterComponent)

UROPBossEncounterComponent::UROPBossEncounterComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
    bWantsInitializeComponent = true;
}

void UROPBossEncounterComponent::InitializeComponent()
{
    Super::InitializeComponent();

    /* 실제 플레이 월드에서만 (블루프린트 에디터의 미리보기 월드 등은 제외).
       GameMode가 생길 때(레벨 액터의 BeginPlay보다 앞) 맵에 놓인 포인트를 모아 둔다 */
    if (GetWorld() && GetWorld()->IsGameWorld())
    {
        CollectSpawnPoints();
    }
}

#pragma region [Member Functions]
bool UROPBossEncounterComponent::SpawnBoss()
{
    /* 이미 있거나 다음 페이즈로 바뀌는 중이면 새로 스폰하지 않는다 */
    if (CurrentBoss.IsValid() || PendingPointIndex != INDEX_NONE)
    {
        return true;
    }

    /* 시작할 때 못 모았으면(늦게 로드된 레벨 등) 한 번 더 모은다 */
    if (SpawnPoints.IsEmpty())
    {
        CollectSpawnPoints();
    }

    /* 새 보스전 : 대사 기록을 비운다 */
    MonologueRecords.Reset();
    MonologueBusyUntil = 0.0;

    /* 첫 페이즈 = 번호가 가장 작은 포인트 */
    if (SpawnBossFromIndex(0))
    {
        return true;
    }

    UE_LOG(LogROPGame, Warning, TEXT("Boss spawn failed or no boss spawn point in this map"));
    return false;
}

bool UROPBossEncounterComponent::SpawnBossFromIndex(int32 StartIndex)
{
    const int32 Index = FindUsablePointIndex(StartIndex);
    if (Index == INDEX_NONE)
    {
        return false;
    }

    AROPMonsterBase* Boss = SpawnBossAt(SpawnPoints[Index].Get());
    if (!Boss)
    {
        return false;
    }

    UnbindBossDeath();
    UnbindBossSkill();
    CurrentBoss = Boss;
    CurrentPointIndex = Index;
    BindBossDeath(Boss);
    BindBossSkill(Boss);
    PublishCurrentBoss();

    /* 이미 전투 중에 나온 보스(다음 페이즈)면 대상을 바로 알려 준다 */
    ApplyEngagedTargets(Boss);
    return true;
}

int32 UROPBossEncounterComponent::FindUsablePointIndex(int32 StartIndex) const
{
    for (int32 Index = FMath::Max(StartIndex, 0); Index < SpawnPoints.Num(); ++Index)
    {
        if (SpawnPoints[Index].IsValid())
        {
            return Index;
        }
    }

    return INDEX_NONE;
}

void UROPBossEncounterComponent::EngageBoss(const TArray<AROPCharacterBase*>& Targets)
{
    EngagedTargets.Reset();
    for (AROPCharacterBase* Target : Targets)
    {
        if (IsValid(Target))
        {
            EngagedTargets.AddUnique(Target);
        }
    }

    UE_LOG(LogROPGame, Log, TEXT("Boss engaged : Boss[%s] Targets[%d]"), *GetNameSafe(CurrentBoss.Get()), EngagedTargets.Num());

    ApplyEngagedTargets(CurrentBoss.Get());

    NotifyMonologueEvent(EROPBossMonologueEvent::Engage);
}

void UROPBossEncounterComponent::DespawnBoss()
{
    UnbindBossDeath();
    UnbindBossSkill();

    /* 페이즈 전환을 기다리던 중이면 그것도 그만둔다 */
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
    }
    PendingPointIndex = INDEX_NONE;
    EndPhaseBlackout();

    AROPMonsterBase* Boss = CurrentBoss.Get();
    CurrentBoss.Reset();
    CurrentPointIndex = INDEX_NONE;
    EngagedTargets.Reset();
    PublishCurrentBoss();

    if (!Boss)
    {
        return;
    }

    UE_LOG(LogROPGame, Log, TEXT("Boss despawned : %s"), *GetNameSafe(Boss));

    DestroyBossActor(Boss);
}

void UROPBossEncounterComponent::CancelPhaseTransition()
{
    UWorld* World = GetWorld();
    const bool bStepScheduled = World && World->GetTimerManager().IsTimerActive(PhaseTransitionTimerHandle);
    if (PendingPointIndex == INDEX_NONE && !bStepScheduled)
    {
        return;
    }

    UE_LOG(LogROPGame, Log, TEXT("Boss phase transition cancelled : %s"),
        PendingPointIndex != INDEX_NONE ? TEXT("before swap (next boss will not spawn)") : TEXT("after swap (blackout lifted)"));

    if (World)
    {
        World->GetTimerManager().ClearTimer(PhaseTransitionTimerHandle);
    }
    PendingPointIndex = INDEX_NONE;
    EndPhaseBlackout();
}

void UROPBossEncounterComponent::DestroyBossActor(AROPMonsterBase* Boss) const
{
    if (!Boss)
    {
        return;
    }

    /* AI 컨트롤러는 폰이 사라져도 남으므로 같이 없앤다 */
    AController* Controller = Boss->GetController();
    Boss->Destroy();
    if (Controller && !Controller->IsPlayerController())
    {
        Controller->Destroy();
    }
}

void UROPBossEncounterComponent::CollectSpawnPoints()
{
    SpawnPoints.Reset();

    UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    TArray<AROPBossSpawnPoint*> Found;
    for (TActorIterator<AROPBossSpawnPoint> It(World); It; ++It)
    {
        Found.Add(*It);
    }

    Found.Sort([](const AROPBossSpawnPoint& A, const AROPBossSpawnPoint& B) { return A.GetPhaseIndex() < B.GetPhaseIndex(); });

    for (int32 Index = 0; Index < Found.Num(); ++Index)
    {
        if (Index > 0 && Found[Index]->GetPhaseIndex() == Found[Index - 1]->GetPhaseIndex())
        {
            UE_LOG(LogROPGame, Warning, TEXT("Boss spawn points share a phase index %d : %s, %s"),
                Found[Index]->GetPhaseIndex(), *GetNameSafe(Found[Index - 1]), *GetNameSafe(Found[Index]));
        }
        SpawnPoints.Add(Found[Index]);
    }

    UE_LOG(LogROPGame, Log, TEXT("Boss spawn points collected : %d"), SpawnPoints.Num());
}

AROPMonsterBase* UROPBossEncounterComponent::SpawnBossAt(const AROPBossSpawnPoint* SpawnPoint) const
{
    UWorld* World = GetWorld();
    const TSubclassOf<AROPMonsterBase> BossClass = SpawnPoint ? SpawnPoint->GetBossClass() : nullptr;
    if (!World || !BossClass)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Boss spawn failed : spawn point %s has no boss class"), *GetNameSafe(SpawnPoint));
        return nullptr;
    }

    const AROPMonsterBase* DefaultBoss = BossClass->GetDefaultObject<AROPMonsterBase>();
    const UCapsuleComponent* DefaultCapsule = DefaultBoss ? DefaultBoss->GetCapsuleComponent() : nullptr;
    const float CapsuleHalfHeight = DefaultCapsule ? DefaultCapsule->GetScaledCapsuleHalfHeight() : 0.0f;

    const FVector SpawnLocation = ResolveSpawnLocation(SpawnPoint, CapsuleHalfHeight);
    const FRotator SpawnRotation(0.0f, SpawnPoint->GetActorRotation().Yaw, 0.0f);

    /* 빈 경기장 한가운데라 겹칠 것이 없다. 스폰 실패로 보스전이 막히지 않게 항상 스폰한다 */
    FActorSpawnParameters SpawnParams;
    SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

    AROPMonsterBase* Boss = World->SpawnActor<AROPMonsterBase>(BossClass, SpawnLocation, SpawnRotation, SpawnParams);
    if (!Boss)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Boss spawn failed : %s at %s"), *GetNameSafe(BossClass), *GetNameSafe(SpawnPoint));
        return nullptr;
    }

    /* 경기장 가운데로 뛰는 스킬이 쓸 자리. 고정된 자리라 스폰할 때 한 번만 등록한다 */
    if (UMotionWarpingComponent* MotionWarpingComp = UROPGameplayFunctionLibrary::GetMotionWarpingComponent(Boss))
    {
        MotionWarpingComp->AddOrUpdateWarpTargetFromTransform(ArenaCenterWarpTargetName, SpawnPoint->GetArenaCenterTransform());
    }

    UE_LOG(LogROPGame, Log, TEXT("Boss spawned : %s Point[%s] Phase[%d] Location[%s] Yaw[%.1f] Controller[%s]"),
        *GetNameSafe(Boss), *GetNameSafe(SpawnPoint), SpawnPoint->GetPhaseIndex(), *SpawnLocation.ToCompactString(), SpawnRotation.Yaw,
        *GetNameSafe(Boss->GetController()));

    return Boss;
}

void UROPBossEncounterComponent::ApplyEngagedTargets(AROPMonsterBase* Boss) const
{
    AROPAIController* AIController = Boss ? Cast<AROPAIController>(Boss->GetController()) : nullptr;
    if (!AIController || EngagedTargets.IsEmpty())
    {
        return;
    }

    TArray<AROPCharacterBase*> Targets;
    for (const TWeakObjectPtr<AROPCharacterBase>& Target : EngagedTargets)
    {
        if (AROPCharacterBase* TargetCharacter = Target.Get())
        {
            Targets.Add(TargetCharacter);
        }
    }

    AIController->SetForcedCandidates(Targets);
}

void UROPBossEncounterComponent::PublishCurrentBoss() const
{
    const UWorld* World = GetWorld();
    if (AROPGSInGame* InGameGS = World ? World->GetGameState<AROPGSInGame>() : nullptr)
    {
        InGameGS->SetCurrentBoss(CurrentBoss.Get());
    }
}

void UROPBossEncounterComponent::BindBossDeath(AROPMonsterBase* Boss)
{
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Boss);
    if (!ASC)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Boss death watch failed : %s has no AbilitySystemComponent"), *GetNameSafe(Boss));
        return;
    }

    BoundBossAbilitySystemComponent = ASC;
    BossDeadTagHandle = ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
        .AddUObject(this, &ThisClass::HandleBossDeadTagChanged);
}

void UROPBossEncounterComponent::UnbindBossDeath()
{
    if (UAbilitySystemComponent* ASC = BoundBossAbilitySystemComponent.Get())
    {
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).Remove(BossDeadTagHandle);
    }

    BoundBossAbilitySystemComponent.Reset();
    BossDeadTagHandle.Reset();
}

void UROPBossEncounterComponent::BindBossSkill(AROPMonsterBase* Boss)
{
    UROPMonsterSkillComponent* SkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Boss);
    if (!SkillComponent)
    {
        return;
    }

    BoundBossSkillComponent = SkillComponent;
    BossSkillStartedHandle = SkillComponent->OnSkillStarted.AddUObject(this, &ThisClass::HandleBossSkillStarted);
}

void UROPBossEncounterComponent::UnbindBossSkill()
{
    if (UROPMonsterSkillComponent* SkillComponent = BoundBossSkillComponent.Get())
    {
        SkillComponent->OnSkillStarted.Remove(BossSkillStartedHandle);
    }

    BoundBossSkillComponent.Reset();
    BossSkillStartedHandle.Reset();

    /* 이 보스의 스킬 때문에 예약한 대사와 사용 횟수도 정리한다 */
    ClearDelayedMonologues();
    BossSkillUseCounts.Reset();
}

void UROPBossEncounterComponent::HandleBossSkillStarted(const UROPMonsterSkillData* Skill)
{
    if (!Skill)
    {
        return;
    }

    /* 표의 스킬 이름 = 원작 스킬 코드. 스킬 데이터에 코드가 비어 있으면 동작 이름으로 본다 */
    NotifyMonologueEvent(EROPBossMonologueEvent::UseSkill, Skill->OriginalCodeName.IsNone() ? Skill->ActionName : Skill->OriginalCodeName);
}

void UROPBossEncounterComponent::HandleBossDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    if (NewCount <= 0)
    {
        return;
    }

    /* 한 번만 처리한다 */
    UnbindBossDeath();
    UnbindBossSkill();

    NotifyMonologueEvent(EROPBossMonologueEvent::BossDead);

    UE_LOG(LogROPGame, Log, TEXT("Boss dead : %s Point[%d / %d]"), *GetNameSafe(CurrentBoss.Get()), CurrentPointIndex + 1, SpawnPoints.Num());

    /* 다음 페이즈가 있으면 : 죽는 동작을 보여 준 뒤(PhaseTransitionDelay) 다음 보스로 바꾼다.
       그동안 지금 보스는 죽은 보스 그대로다 (체력바는 0으로 남는다) */
    const int32 NextPointIndex = FindUsablePointIndex(CurrentPointIndex + 1);
    if (NextPointIndex != INDEX_NONE)
    {
        PendingPointIndex = NextPointIndex;

        UE_LOG(LogROPGame, Log, TEXT("Boss phase transition started : Next[%d / %d] Delay[%.2f] Fade[%.2f] Hold[%.2f]"),
            NextPointIndex + 1, SpawnPoints.Num(), PhaseTransitionDelay, PhaseBlackoutFadeTime, PhaseBlackoutHoldTime);

        SchedulePhaseStep(PhaseTransitionDelay, &ThisClass::BeginPhaseBlackout);
        return;
    }

    /* 마지막 페이즈였다. 지금 보스는 비우지 않는다 (체력이 0으로 떨어지는 것을 보여 줄 수 있게) */
    OnAllBossesDefeated.Broadcast();
}

void UROPBossEncounterComponent::SchedulePhaseStep(float Delay, void (UROPBossEncounterComponent::*Step)())
{
    UWorld* World = GetWorld();
    if (World && Delay > 0.0f)
    {
        World->GetTimerManager().SetTimer(PhaseTransitionTimerHandle, this, Step, Delay, false);
    }
    else
    {
        (this->*Step)();
    }
}

void UROPBossEncounterComponent::SetPhaseBlackout(bool bBlackout) const
{
    const UWorld* World = GetWorld();
    if (AROPGSInGame* InGameGS = World ? World->GetGameState<AROPGSInGame>() : nullptr)
    {
        InGameGS->SetBossPhaseBlackout(bBlackout);
    }
}

void UROPBossEncounterComponent::BeginPhaseBlackout()
{
    if (PendingPointIndex == INDEX_NONE)
    {
        return;
    }

    /* 모든 플레이어의 화면이 어두워진다. 다 어두워졌을 때 보스를 바꾼다 */
    SetPhaseBlackout(true);
    SchedulePhaseStep(PhaseBlackoutFadeTime, &ThisClass::SwapToPendingPhase);
}

void UROPBossEncounterComponent::EndPhaseBlackout()
{
    SetPhaseBlackout(false);

    /* 다음 페이즈 보스의 전투 시작 대사 (화면이 밝아지는 때에 맞춘다) */
    NotifyMonologueEvent(EROPBossMonologueEvent::Engage);
}

void UROPBossEncounterComponent::SwapToPendingPhase()
{
    const int32 NextPointIndex = PendingPointIndex;
    PendingPointIndex = INDEX_NONE;
    if (NextPointIndex == INDEX_NONE)
    {
        return;
    }

    /* 죽은 보스를 치우고 다음 페이즈 보스를 세운다 */
    AROPMonsterBase* DeadBoss = CurrentBoss.Get();
    CurrentBoss.Reset();
    DestroyBossActor(DeadBoss);

    /* 화면이 검은 동안 플레이어를 다시 세울 수 있게 알린다 (다음 보스가 나오기 전) */
    OnPhaseSwapping.Broadcast();

    if (SpawnBossFromIndex(NextPointIndex))
    {
        UE_LOG(LogROPGame, Log, TEXT("Boss phase transition done : Boss[%s] Point[%d / %d]"),
            *GetNameSafe(CurrentBoss.Get()), CurrentPointIndex + 1, SpawnPoints.Num());

        /* 검은 화면을 잠깐 더 두었다가 밝힌다 (새 보스가 클라이언트에 도착할 시간) */
        SchedulePhaseStep(PhaseBlackoutHoldTime, &ThisClass::EndPhaseBlackout);
        return;
    }

    /* 다음 보스를 세우지 못했다. 보스전이 막히지 않게 클리어로 넘긴다 */
    UE_LOG(LogROPGame, Warning, TEXT("Boss phase transition failed : next boss not spawned. Treating as defeated"));
    EndPhaseBlackout();
    CurrentPointIndex = INDEX_NONE;
    PublishCurrentBoss();
    OnAllBossesDefeated.Broadcast();
}

FVector UROPBossEncounterComponent::ResolveSpawnLocation(const AROPBossSpawnPoint* SpawnPoint, float CapsuleHalfHeight) const
{
    const FVector PointLocation = SpawnPoint->GetActorLocation();
    float FloorZ = PointLocation.Z;

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPBossSpawnFloor), false, SpawnPoint);
    FHitResult Hit;
    const FVector TraceStart = PointLocation + FVector(0.0f, 0.0f, FloorTraceUp);
    const FVector TraceEnd = PointLocation - FVector(0.0f, 0.0f, FloorTraceDown);
    if (GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ROPCollision::LIK, QueryParams))
    {
        FloorZ = Hit.ImpactPoint.Z;
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("Boss spawn : floor not found under %s. Using the point height"), *GetNameSafe(SpawnPoint));
    }

    return FVector(PointLocation.X, PointLocation.Y, FloorZ + CapsuleHalfHeight);
}
#pragma endregion

void UROPBossEncounterComponent::NotifyMonologueEvent(EROPBossMonologueEvent Event, FName SkillName)
{
    const AROPMonsterBase* Boss = CurrentBoss.Get();
    UWorld* World = GetWorld();
    const UROPSoundSubsystem* MonologueSubsystem = UROPSoundSubsystem::Get(this);
    if (!Boss || !World || !MonologueSubsystem)
    {
        return;
    }

    const bool bIsSkill = Event == EROPBossMonologueEvent::UseSkill;
    const int32 SkillUse = bIsSkill ? ++BossSkillUseCounts.FindOrAdd(SkillName) : 0;

    TArray<FName> RowNames;
    MonologueSubsystem->FindMonologueRowNames(Boss->GetClass(), Event, SkillName, RowNames);

    /* 늦게 말하는 대사는 맞는 것을 모두 예약하고, 바로 말하는 대사는 처음 되는 묶음 하나만 말한다 */
    bool bPlayed = false;
    for (const FName& RowName : RowNames)
    {
        const FROPBossMonologueRow* Row = MonologueSubsystem->FindMonologueRow(RowName);
        if (!Row)
        {
            continue;
        }

        /* 몇 번째 쓰는 스킬인지에 따라 달라지는 대사 */
        if (bIsSkill)
        {
            const int32 UsesAfterFirst = SkillUse - Row->FirstSkillUse;
            const bool bUseMatches = UsesAfterFirst == 0
                || (UsesAfterFirst > 0 && Row->SkillUseInterval > 0 && UsesAfterFirst % Row->SkillUseInterval == 0);
            if (!bUseMatches)
            {
                continue;
            }
        }

        if (Row->Delay > 0.f)
        {
            FTimerHandle& Timer = DelayedMonologueTimers.AddDefaulted_GetRef();
            World->GetTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &ThisClass::HandleDelayedMonologue, RowName), Row->Delay, false);
            continue;
        }

        if (!bPlayed)
        {
            /* 사망 대사는 언제나 나오던 대사를 끊는다 */
            bPlayed = TryPlayMonologueRow(RowName, Row->bInterruptCurrent || Event == EROPBossMonologueEvent::BossDead);
        }
    }
}

bool UROPBossEncounterComponent::TryPlayMonologueRow(FName RowName, bool bInterrupt)
{
    UWorld* World = GetWorld();
    const UROPSoundSubsystem* MonologueSubsystem = UROPSoundSubsystem::Get(this);
    const FROPBossMonologueRow* Row = MonologueSubsystem ? MonologueSubsystem->FindMonologueRow(RowName) : nullptr;
    AROPGSInGame* InGameGS = World ? World->GetGameState<AROPGSInGame>() : nullptr;
    if (!InGameGS || !Row || Row->Lines.IsEmpty())
    {
        return false;
    }

    /* 다른 대사가 나오는 중이면 겹쳐 말하지 않는다 */
    const double Now = World->GetTimeSeconds();
    if (Now < MonologueBusyUntil && !bInterrupt)
    {
        return false;
    }

    /* 간격·횟수 */
    FMonologueRecord& Record = MonologueRecords.FindOrAdd(RowName);
    if (Now < Record.NextAllowedTime || (Row->MaxCount > 0 && Record.PlayCount >= Row->MaxCount))
    {
        return false;
    }

    const int32 LineIndex = FMath::RandRange(0, FMath::Min(Row->Lines.Num(), 255) - 1);
    Record.NextAllowedTime = Now + Row->Cooldown;
    ++Record.PlayCount;
    MonologueBusyUntil = Now + Row->Lines[LineIndex].Duration;

    UE_LOG(LogROPGame, Log, TEXT("Boss monologue : %s[%d] Event[%s] Boss[%s] Count[%d]"),
        *RowName.ToString(), LineIndex, *UEnum::GetValueAsString(Row->Event), *GetNameSafe(CurrentBoss.Get()), Record.PlayCount);

    InGameGS->MulticastBossMonologue(RowName, static_cast<uint8>(LineIndex));
    return true;
}

void UROPBossEncounterComponent::HandleDelayedMonologue(FName RowName)
{
    const UROPSoundSubsystem* MonologueSubsystem = UROPSoundSubsystem::Get(this);
    const FROPBossMonologueRow* Row = MonologueSubsystem ? MonologueSubsystem->FindMonologueRow(RowName) : nullptr;
    if (!Row || !CurrentBoss.IsValid() || AreAllEngagedTargetsDown())
    {
        return;
    }

    TryPlayMonologueRow(RowName, Row->bInterruptCurrent);
}

void UROPBossEncounterComponent::ClearDelayedMonologues()
{
    if (UWorld* World = GetWorld())
    {
        for (FTimerHandle& Timer : DelayedMonologueTimers)
        {
            World->GetTimerManager().ClearTimer(Timer);
        }
    }

    DelayedMonologueTimers.Reset();
}

bool UROPBossEncounterComponent::AreAllEngagedTargetsDown() const
{
    if (EngagedTargets.IsEmpty())
    {
        return false;
    }

    for (const TWeakObjectPtr<AROPCharacterBase>& Target : EngagedTargets)
    {
        if (Target.IsValid() && !UROPGameplayFunctionLibrary::IsDownedOrDead(Target.Get()))
        {
            return false;
        }
    }

    return true;
}
