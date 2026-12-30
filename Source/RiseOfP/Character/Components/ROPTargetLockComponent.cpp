// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPTargetLockComponent.h"
#include <Game/State/InGame/ROPGSInGame.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/Interface/ROPTargetLockInterface.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerController.h>
#include <Engine/World.h>
#include <Engine/OverlapResult.h>
#include <Components/PrimitiveComponent.h>
#include <DrawDebugHelpers.h>
#include <Net/UnrealNetwork.h>

UROPTargetLockComponent::UROPTargetLockComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    SetIsReplicatedByDefault(true);
}

#pragma region[Parent Functions Override]
void UROPTargetLockComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    /* 조작 중인 클라이언트는 자기가 정한 값을 쓴다 (서버가 거절하면 ClientRejectLockedTarget으로 맞춘다) */
    DOREPLIFETIME_CONDITION(UROPTargetLockComponent, LockedTarget, COND_SkipOwner);
}

void UROPTargetLockComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    if (IsLocallyControlledOwner())
    {
        TickOwnerValidation(DeltaTime);
    }
    else if (GetOwnerRole() == ROLE_Authority)
    {
        TickServerValidation();
    }
}

void UROPTargetLockComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (IsLocallyControlledOwner())
    {
        if (IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(LockedTarget))
        {
            TargetInterface->SetTargetLockMarkerVisible(false);
        }
    }

    LockedTarget = nullptr;
    OnLockedTargetChanged.Clear();

    Super::EndPlay(EndPlayReason);
}
#pragma endregion

#pragma region[Member Functions]
bool UROPTargetLockComponent::TryLockOn()
{
    if (!IsLocallyControlledOwner())
    {
        return false;
    }

    AActor* NewTarget = FindBestTarget(nullptr);
    if (nullptr == NewTarget)
    {
        return false;
    }

    SetLockedTarget(NewTarget, true);
    return true;
}

void UROPTargetLockComponent::ReleaseLock()
{
    if (!IsLocallyControlledOwner() || nullptr == LockedTarget)
    {
        return;
    }

    SetLockedTarget(nullptr, true);
}

void UROPTargetLockComponent::AddSwitchInput(float InputX)
{
    if (!HasLockedTarget() || FMath::IsNearlyZero(InputX))
    {
        return;
    }

    /* 전환 직후에는 같은 휘두름의 나머지 입력으로 한 번 더 넘어가지 않게 입력을 버린다 */
    const double Now = GetWorld()->GetTimeSeconds();
    if (Now - LastSwitchTime < SwitchCooldown)
    {
        SwitchInputAccum = 0.f;
        return;
    }

    /* 방향이 바뀌면 반대쪽으로 쌓인 값은 버린다 */
    if (SwitchInputAccum * InputX < 0.f)
    {
        SwitchInputAccum = 0.f;
    }

    SwitchInputAccum += InputX;

    if (FMath::Abs(SwitchInputAccum) < SwitchInputThreshold)
    {
        return;
    }

    const float Direction = FMath::Sign(SwitchInputAccum);
    SwitchInputAccum = 0.f;

    AActor* NewTarget = FindSwitchTarget(Direction);
    if (bDrawDebug)
    {
        ROP_SUBLOG(LogROPPlayer, Log, TEXT("Switch %s -> %s"), Direction > 0.f ? TEXT("Right") : TEXT("Left"), *GetNameSafe(NewTarget));
    }

    if (NewTarget)
    {
        LastSwitchTime = Now;
        SetLockedTarget(NewTarget, true);
    }
}

bool UROPTargetLockComponent::GetLockedTargetLocation(FVector& OutLocation) const
{
    const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(LockedTarget);
    if (!IsValid(LockedTarget) || nullptr == TargetInterface)
    {
        return false;
    }

    OutLocation = TargetInterface->GetTargetLockLocation();
    return true;
}

AActor* UROPTargetLockComponent::FindAttackTarget() const
{
    /* 1. 잠금 대상 */
    if (IsValid(LockedTarget))
    {
        return LockedTarget;
    }

    /* 2. 근처 후보 중 앞쪽 각도 안에서 가장 가까운 대상 */
    return FindNearestTargetInFront(AttackTargetSearchRadius, AttackTargetSearchHalfAngle);
}

AActor* UROPTargetLockComponent::FindNearestTargetInFront(float Radius, float HalfAngle) const
{
    const AActor* OwnerActor = GetOwner();
    if (nullptr == OwnerActor)
    {
        return nullptr;
    }

    TArray<AActor*> Candidates;
    GatherCandidates(Radius, Candidates);

    const FVector Origin = OwnerActor->GetActorLocation();
    const FVector Forward = OwnerActor->GetActorForwardVector().GetSafeNormal2D();
    const float MinDot = FMath::Cos(FMath::DegreesToRadians(HalfAngle));

    AActor* BestTarget = nullptr;
    /* 겹침 검사는 캡슐이 구에 닿기만 해도 잡히므로 중심 거리로 다시 거른다 */
    float BestDistSq = FMath::Square(Radius);

    for (AActor* Candidate : Candidates)
    {
        const FVector ToCandidate = Candidate->GetActorLocation() - Origin;
        const float DistSq = ToCandidate.SizeSquared2D();
        if (DistSq > BestDistSq)
        {
            continue;
        }

        if (FVector::DotProduct(ToCandidate.GetSafeNormal2D(), Forward) < MinDot)
        {
            continue;
        }

        BestTarget = Candidate;
        BestDistSq = DistSq;
    }

    return BestTarget;
}

bool UROPTargetLockComponent::IsLocallyControlledOwner() const
{
    const APawn* OwnerPawn = GetOwner<APawn>();
    return OwnerPawn && OwnerPawn->IsLocallyControlled();
}

APlayerController* UROPTargetLockComponent::GetOwnerPlayerController() const
{
    const APawn* OwnerPawn = GetOwner<APawn>();
    return OwnerPawn ? OwnerPawn->GetController<APlayerController>() : nullptr;
}

bool UROPTargetLockComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
    APlayerController* PlayerController = GetOwnerPlayerController();
    if (nullptr == PlayerController || !PlayerController->IsLocalController())
    {
        return false;
    }

    PlayerController->GetPlayerViewPoint(OutLocation, OutRotation);
    return true;
}

void UROPTargetLockComponent::SetLockedTarget(AActor* NewTarget, bool bSendToServer)
{
    AActor* OldTarget = LockedTarget;

    /* 마커는 잠근 플레이어 화면에만 : 조작 중인 머신에서만 켜고 끈다 */
    if (OldTarget != NewTarget && IsLocallyControlledOwner())
    {
        if (IROPTargetLockInterface* OldInterface = IsValid(OldTarget) ? Cast<IROPTargetLockInterface>(OldTarget) : nullptr)
        {
            OldInterface->SetTargetLockMarkerVisible(false);
        }
        if (IROPTargetLockInterface* NewInterface = Cast<IROPTargetLockInterface>(NewTarget))
        {
            NewInterface->SetTargetLockMarkerVisible(true);
        }
    }

    LockedTarget = NewTarget;
    OccludedTime = 0.f;
    SwitchInputAccum = 0.f;

    UpdateTickEnabled();

    /* 리슨 서버의 호스트는 자신이 서버이므로 RPC 없이 값이 곧 서버 값이다 */
    if (bSendToServer && GetOwnerRole() != ROLE_Authority)
    {
        ServerSetLockedTarget(NewTarget);
    }

    if (OldTarget != NewTarget)
    {
        OnLockedTargetChanged.Broadcast(OldTarget, NewTarget);
    }
}

float UROPTargetLockComponent::GetLockOnDistanceFor(const AActor* Target) const
{
    /* 인게임이 아닌 맵(호텔, 개발 맵)에는 인게임 GameState가 없다 → 기본 거리 */
    const UWorld* World = GetWorld();
    const AROPGSInGame* InGameGS = World ? World->GetGameState<AROPGSInGame>() : nullptr;
    const bool bIsCurrentBoss = Target && InGameGS && Target == InGameGS->GetCurrentBoss();

    return bIsCurrentBoss ? BossLockOnDistance : LockOnDistance;
}

float UROPTargetLockComponent::GetLoseDistanceFor(const AActor* Target) const
{
    const float LoseRatio = LockOnDistance > 0.f ? LoseDistance / LockOnDistance : 1.f;
    return GetLockOnDistanceFor(Target) * FMath::Max(LoseRatio, 1.f);
}

void UROPTargetLockComponent::GatherCandidates(float Radius, TArray<AActor*>& OutCandidates) const
{
    UWorld* World = GetWorld();
    const AActor* OwnerActor = GetOwner();
    if (nullptr == World || nullptr == OwnerActor)
    {
        return;
    }

    /* 몬스터 캡슐(ROPNPCCapsule)의 오브젝트 타입은 Pawn */
    TArray<FOverlapResult> Overlaps;
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPTargetLockGather), false, OwnerActor);
    World->OverlapMultiByObjectType(
        Overlaps,
        OwnerActor->GetActorLocation(),
        FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(Radius),
        QueryParams);

    for (const FOverlapResult& Overlap : Overlaps)
    {
        AActor* Candidate = Overlap.GetActor();
        if (!IsValid(Candidate) || Candidate == OwnerActor)
        {
            continue;
        }

        const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(Candidate);
        if (nullptr == TargetInterface || !TargetInterface->CanBeTargetLocked())
        {
            continue;
        }

        OutCandidates.AddUnique(Candidate);
    }
}

AActor* UROPTargetLockComponent::FindBestTarget(const AActor* ExcludeActor) const
{
    FVector ViewLocation;
    FRotator ViewRotation;
    if (!GetViewPoint(ViewLocation, ViewRotation))
    {
        return nullptr;
    }

    const AActor* OwnerActor = GetOwner();
    const FVector OwnerLocation = OwnerActor->GetActorLocation();
    const FVector ViewForward = ViewRotation.Vector();

    TArray<AActor*> Candidates;
    GatherCandidates(FMath::Max(LockOnDistance, BossLockOnDistance), Candidates);

    AActor* BestTarget = nullptr;
    float BestScore = TNumericLimits<float>::Max();

    for (AActor* Candidate : Candidates)
    {
        if (Candidate == ExcludeActor)
        {
            continue;
        }

        const FVector TargetLocation = Cast<IROPTargetLockInterface>(Candidate)->GetTargetLockLocation();

        /* 거리는 카메라가 아니라 플레이어 기준 */
        const float Distance = FVector::Dist(OwnerLocation, TargetLocation);
        if (Distance > GetLockOnDistanceFor(Candidate))
        {
            continue;
        }

        /* 각도는 카메라 정면 기준 */
        const FVector ToTarget = (TargetLocation - ViewLocation).GetSafeNormal();
        const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ViewForward, ToTarget), -1.f, 1.f)));
        if (AngleDeg > MaxLockAngle)
        {
            continue;
        }

        const float Score = AngleWeight * (AngleDeg / MaxLockAngle) + DistanceWeight * (Distance / LockOnDistance);
        if (Score >= BestScore)
        {
            continue;
        }

        /* 가림 검사는 비싸므로 점수가 더 좋을 때만 */
        if (!IsTargetVisible(Candidate, ViewLocation))
        {
            continue;
        }

        BestScore = Score;
        BestTarget = Candidate;
    }

    return BestTarget;
}

AActor* UROPTargetLockComponent::FindSwitchTarget(float Direction) const
{
    if (!HasLockedTarget())
    {
        return nullptr;
    }

    FVector ViewLocation;
    FRotator ViewRotation;
    if (!GetViewPoint(ViewLocation, ViewRotation))
    {
        return nullptr;
    }

    const FVector OwnerLocation = GetOwner()->GetActorLocation();

    /* 플레이어에서 대상을 바라보는 수평 각도 (월드 Yaw). 오른쪽으로 돌수록 Yaw가 커진다 */
    auto GetYawFromOwner = [&OwnerLocation](const FVector& Location)
    {
        return (Location - OwnerLocation).GetSafeNormal2D().Rotation().Yaw;
    };

    FVector CurrentLocation;
    GetLockedTargetLocation(CurrentLocation);
    const float CurrentYaw = GetYawFromOwner(CurrentLocation);

    TArray<AActor*> Candidates;
    GatherCandidates(FMath::Max(LockOnDistance, BossLockOnDistance), Candidates);

    AActor* BestTarget = nullptr;
    float BestScore = TNumericLimits<float>::Max();

    for (AActor* Candidate : Candidates)
    {
        if (Candidate == LockedTarget)
        {
            continue;
        }

        const FVector TargetLocation = Cast<IROPTargetLockInterface>(Candidate)->GetTargetLockLocation();

        const float Distance = FVector::Dist(OwnerLocation, TargetLocation);
        if (Distance > GetLockOnDistanceFor(Candidate))
        {
            continue;
        }

        /* 입력 방향으로 돌아간 각도만 (반대쪽, 거의 같은 방향은 제외) */
        const float DeltaYaw = FMath::FindDeltaAngleDegrees(CurrentYaw, GetYawFromOwner(TargetLocation));
        const float SignedDelta = DeltaYaw * Direction;
        if (SignedDelta <= 1.f || SignedDelta > MaxSwitchAngle)
        {
            continue;
        }

        const float Score = (SignedDelta / MaxSwitchAngle) + SwitchDistanceWeight * (Distance / LockOnDistance);
        if (Score >= BestScore)
        {
            continue;
        }

        if (!IsTargetVisible(Candidate, ViewLocation))
        {
            continue;
        }

        BestScore = Score;
        BestTarget = Candidate;
    }

    return BestTarget;
}

bool UROPTargetLockComponent::IsTargetUsable(const AActor* Target, float MaxDistance) const
{
    const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(Target);
    if (!IsValid(Target) || nullptr == TargetInterface || !TargetInterface->CanBeTargetLocked())
    {
        return false;
    }

    const float DistanceSq = FVector::DistSquared(GetOwner()->GetActorLocation(), TargetInterface->GetTargetLockLocation());
    return DistanceSq <= FMath::Square(MaxDistance);
}

bool UROPTargetLockComponent::IsTargetVisible(const AActor* Target, const FVector& ViewLocation) const
{
    UWorld* World = GetWorld();
    const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(Target);
    if (nullptr == World || nullptr == TargetInterface)
    {
        return false;
    }

    TArray<FVector> CheckPoints;
    TargetInterface->GetTargetLockCheckPoints(CheckPoints);

    /* 자기 캐릭터와 붙어 있는 액터(무기 등)는 처음부터 뺀다 */
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPTargetLockVisibility), false, GetOwner());
    TArray<AActor*> AttachedActors;
    GetOwner()->GetAttachedActors(AttachedActors, true, true);
    QueryParams.AddIgnoredActors(AttachedActors);

    constexpr int32 MaxRetrace = 4;

    for (const FVector& Point : CheckPoints)
    {
        FCollisionQueryParams PointParams = QueryParams;

        for (int32 Attempt = 0; Attempt <= MaxRetrace; ++Attempt)
        {
            FHitResult Hit;
            const bool bHit = World->LineTraceSingleByChannel(Hit, ViewLocation, Point, ROPCollision::TargetOcclusion, PointParams);

            if (!bHit || Hit.GetActor() == Target)
            {
                if (bDrawDebug)
                {
                    DrawDebugLine(World, ViewLocation, Point, FColor::Green, false, 1.f);
                }
                return true;
            }

            /* 게임에서 보이지 않는 콜리전(블로킹 볼륨, 숨긴 프록시 등)은 시야를 가리지 않는다 -> 빼고 다시 쏜다 */
            UPrimitiveComponent* HitComponent = Hit.GetComponent();
            const AActor* HitActor = Hit.GetActor();
            const bool bHiddenBlocker =
                (HitComponent && (!HitComponent->IsVisible() || HitComponent->bHiddenInGame)) ||
                (HitActor && HitActor->IsHidden());

            if (!bHiddenBlocker || nullptr == HitComponent)
            {
                if (bDrawDebug)
                {
                    DrawDebugLine(World, ViewLocation, Hit.ImpactPoint, FColor::Red, false, 1.f);
                }
                break;
            }

            PointParams.AddIgnoredComponent(HitComponent);
        }
    }

    return false;
}

void UROPTargetLockComponent::TickOwnerValidation(float DeltaTime)
{
    /* 쌓인 전환 입력은 시간이 지나면 줄어든다 */
    SwitchInputAccum *= FMath::Exp(-SwitchInputDecay * DeltaTime);

    if (nullptr == LockedTarget)
    {
        UpdateTickEnabled();
        return;
    }

    /* 죽거나 사라짐 -> 다음 대상 또는 해제 */
    const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(LockedTarget);
    if (!IsValid(LockedTarget) || nullptr == TargetInterface || !TargetInterface->CanBeTargetLocked())
    {
        AActor* LostTarget = LockedTarget;
        AActor* NextTarget = bAutoSwitchOnTargetLost ? FindBestTarget(LostTarget) : nullptr;
        SetLockedTarget(NextTarget, true);
        return;
    }

    /* 멀어짐 -> 해제 */
    if (!IsTargetUsable(LockedTarget, GetLoseDistanceFor(LockedTarget)))
    {
        SetLockedTarget(nullptr, true);
        return;
    }

    /* 가림 -> 여유 시간 동안 계속 가려져 있으면 해제 */
    FVector ViewLocation;
    FRotator ViewRotation;
    if (GetViewPoint(ViewLocation, ViewRotation))
    {
        if (IsTargetVisible(LockedTarget, ViewLocation))
        {
            OccludedTime = 0.f;
        }
        else
        {
            OccludedTime += DeltaTime;
            if (OccludedTime > OcclusionGraceTime)
            {
                SetLockedTarget(nullptr, true);
            }
        }
    }
}

void UROPTargetLockComponent::TickServerValidation()
{
    if (nullptr == LockedTarget)
    {
        UpdateTickEnabled();
        return;
    }

    /* 서버는 회전 계산에만 쓰므로 죽음·거리만 본다. 조작 중인 클라이언트도 같은 검사로 스스로 해제하고 알려 온다 */
    if (!IsTargetUsable(LockedTarget, GetLoseDistanceFor(LockedTarget) * ServerDistanceTolerance))
    {
        AActor* OldTarget = LockedTarget;
        LockedTarget = nullptr;
        UpdateTickEnabled();
        OnLockedTargetChanged.Broadcast(OldTarget, nullptr);
    }
}

void UROPTargetLockComponent::UpdateTickEnabled()
{
    /* 조작 중인 머신과 서버만 검사한다 (다른 클라이언트는 복제 값만 쓴다) */
    const bool bNeedsTick = HasLockedTarget() && (IsLocallyControlledOwner() || GetOwnerRole() == ROLE_Authority);
    SetComponentTickEnabled(bNeedsTick);
}

void UROPTargetLockComponent::ServerSetLockedTarget_Implementation(AActor* NewTarget)
{
    /* 해제는 항상 받아들인다 */
    if (nullptr == NewTarget)
    {
        SetLockedTarget(nullptr, false);
        return;
    }

    if (!IsTargetUsable(NewTarget, GetLoseDistanceFor(NewTarget) * ServerDistanceTolerance))
    {
        ROP_SUBLOG(LogROPPlayer, Warning, TEXT("Rejected lock target [%s]"), *GetNameSafe(NewTarget));
        ClientRejectLockedTarget(LockedTarget);
        return;
    }

    SetLockedTarget(NewTarget, false);
}

void UROPTargetLockComponent::ClientRejectLockedTarget_Implementation(AActor* ServerTarget)
{
    SetLockedTarget(ServerTarget, false);
}

void UROPTargetLockComponent::OnRep_LockedTarget(AActor* OldTarget)
{
    if (OldTarget != LockedTarget)
    {
        OnLockedTargetChanged.Broadcast(OldTarget, LockedTarget);
    }
}
#pragma endregion
