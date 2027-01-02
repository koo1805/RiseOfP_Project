// Fill out your copyright notice in the Description page of Project Settings.


#include "Projectile/ROPProjectileBase.h"
#include <AbilitySystem/ROPHitTarget.h>
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include <AbilitySystem/Abilities/Common/ROPGA_HitReact.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Attributes/ROPAttributeSetMonster.h>
#include <Character/ROPCharacterBase.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Components/ROPPendingHitComponent.h>
#include <Character/Defines/ROPHitResult.h>
#include <Character/Defines/ROPHurtboxQuery.h>
#include <Data/Projectile/ROPProjectileData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Data/SkillHit/ROPSkillHitSubsystem.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Projectile/Components/ROPProjectileMovementComponent.h>

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Components/AudioComponent.h>
#include <Components/SceneComponent.h>
#include <Components/StaticMeshComponent.h>
#include <Engine/StaticMesh.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GameFramework/RotatingMovementComponent.h>
#include <GameplayEffect.h>
#include <HAL/IConsoleManager.h>
#include <Kismet/GameplayStatics.h>
#include <TimerManager.h>
#include <Net/UnrealNetwork.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>
#include <Sound/SoundBase.h>

namespace
{
    // 디버그 (ROP.Debug.HitTrace 1 이상) : 판정 도형 + 로그
    bool IsProjectileDebugEnabled()
    {
        static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
        return HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1;
    }
}

// Sets default values
AROPProjectileBase::AROPProjectileBase()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
    // 겹침 판정은 캐릭터 본이 갱신된 뒤에
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;

    // 이펙트가 있는 투사체만 BeginServer에서 복제를 켬
    bReplicates = false;
    SetReplicatingMovement(true);

    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent")));

    VisualRoot = CreateDefaultSubobject<USceneComponent>(TEXT("VisualRoot"));
    VisualRoot->SetupAttachment(GetRootComponent());

    MovementComponent = CreateDefaultSubobject<UROPProjectileMovementComponent>(TEXT("MovementComponent"));
}

AROPProjectileBase* AROPProjectileBase::SpawnProjectile(const FROPProjectileLaunchParams& Params)
{
    if (nullptr == Params.Data || nullptr == Params.Attacker || false == Params.Attacker->HasAuthority())
    {
        return nullptr;
    }

    UWorld* World = Params.Attacker->GetWorld();
    if (nullptr == World)
    {
        return nullptr;
    }

    AROPProjectileBase* Projectile = World->SpawnActorDeferred<AROPProjectileBase>(
        AROPProjectileBase::StaticClass(), Params.SpawnTransform, Params.Attacker, Cast<APawn>(Params.Attacker),
        ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (nullptr == Projectile)
    {
        return nullptr;
    }

    Projectile->InitProjectile(Params);
    Projectile->FinishSpawning(Params.SpawnTransform);
    return Projectile;
}

// Called when the game starts or when spawned
void AROPProjectileBase::BeginPlay()
{
	Super::BeginPlay();
	
    if (HasAuthority())
    {
        if (nullptr == ProjectileData)
        {
            Destroy();
            return;
        }
        BeginServer();
    }

    if (nullptr == ProjectileData || bExploded)
    {
        return;
    }

    CreateMesh();
    CreateEffect();
    PlayMoveSound();

    if (false == HasAuthority() && ProjectileData->MoveInfo.IsMoving())
    {
        MovementComponent->StartClientMove(VisualRoot, ProjectileData->MoveInfo.GravityScale);
    }
}

void AROPProjectileBase::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    if (bExploded || nullptr == ProjectileData)
    {
        return;
    }

    // 보스가 죽으면 제거 (페이즈 전환 때 남지 않게)
    if (ProjectileData->bRemoveOnAttackerDeath && (false == Attacker.IsValid() || UROPGameplayFunctionLibrary::IsDownedOrDead(Attacker.Get())))
    {
        RemoveProjectile(TEXT("AttackerDead"));
        return;
    }

    CheckOverlap();
    CheckMoveEnd();
    PrevTransform = GetActorTransform();
}

void AROPProjectileBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION(ThisClass, ProjectileData, COND_InitialOnly);
    DOREPLIFETIME(ThisClass, bExploded);
    DOREPLIFETIME(ThisClass, bPlayExplodeEffect);
}

void AROPProjectileBase::PostNetReceiveLocationAndRotation()
{
    // 이동 중 : 이펙트가 새 위치로 부드럽게 따라감
    if (HasActorBegunPlay() && MovementComponent->IsActive())
    {
        const FRepMovement& ServerMovement = GetReplicatedMovement();
        MovementComponent->MoveInterpolationTarget(ServerMovement.Location, ServerMovement.Rotation);
        return;
    }

    Super::PostNetReceiveLocationAndRotation();
}

void AROPProjectileBase::PostNetReceiveVelocity(const FVector& NewVelocity)
{
    Super::PostNetReceiveVelocity(NewVelocity);

    MovementComponent->Velocity = NewVelocity;
}

void AROPProjectileBase::InitProjectile(const FROPProjectileLaunchParams& Params)
{
    ProjectileData = Params.Data;
    Attacker = Params.Attacker;
    AttackerTeam = FGenericTeamId::GetTeamIdentifier(Params.Attacker);
    TargetActor = Params.Target;
    DamageEffectClass = Params.DamageEffectClass;
    ToughPower = Params.ToughPower;
    bFindNearestTarget = Params.bFindNearestTarget;

    UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Params.Attacker);
    if (nullptr == AttackerASC)
    {
        return;
    }

    bMonsterAttacker = (nullptr != AttackerASC->GetSet<UROPAttributeSetMonster>());

    // 속성은 히트 데이터에 속성 타입이 있을 때만 계산에 들어감
    AttackPower.Physical = AttackerASC->GetNumericAttribute(UROPAttributeSetCommon::GetAttackPowerAttribute());
    AttackPower.Element = AttackPower.Physical;

    // 투척 아이템 : 캐릭터 공격력 대신 아이템 값
    if (Params.AttackPower.IsSet())
    {
        AttackPower = Params.AttackPower.GetValue();
    }

    if (!Params.DamageEffectClass)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Projectile : DamageEffectClass is not set (%s)"), *GetNameSafe(ProjectileData));
        return;
    }

    // 가해자 = 공격자, 피해를 낸 것 = 투사체
    FGameplayEffectContextHandle Context = AttackerASC->MakeEffectContext();
    Context.AddInstigator(AttackerASC->GetOwnerActor(), this);
    DamageSpecTemplate = AttackerASC->MakeOutgoingSpec(Params.DamageEffectClass, 1.0f, Context);
}

void AROPProjectileBase::BeginServer()
{
    if (ProjectileData->HasPresentation())
    {
        SetReplicates(true);
    }

    const float LifeTime = FMath::Max(ResolveLifeTime(), 0.01f);
    GetWorldTimerManager().SetTimer(LifeTimerHandle, this, &ThisClass::OnLifeTimeEnd, LifeTime, false);

    PrevTransform = GetActorTransform();

    const bool bHasOverlapHit = ProjectileData->HitInfos.ContainsByPredicate([](const FROPProjectileHitInfo& HitInfo)
        {
            return EROPProjectileHitTiming::Explode != HitInfo.Timing;
        });

    const bool bMoving = ProjectileData->MoveInfo.IsMoving();
    SetActorTickEnabled(bHasOverlapHit || bMoving || ProjectileData->bRemoveOnAttackerDeath);

    if (bMoving)
    {
        MovementComponent->StartMove(ProjectileData->MoveInfo, FindMoveTarget());
    }

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Spawn : %s (Data : %s, LifeTime : %.2f, Location : %s, Yaw : %.1f, Pitch : %.1f)"),
            *GetNameSafe(Attacker.Get()), *GetNameSafe(ProjectileData), LifeTime, *GetActorLocation().ToCompactString(), GetActorRotation().Yaw, GetActorRotation().Pitch);
    }
}

float AROPProjectileBase::ResolveLifeTime() const
{
    if (false == ProjectileData->bUseLifeTimeBySide)
    {
        return ProjectileData->LifeTime;
    }

    // 공격자나 대상이 없으면 정면으로 봄
    const AActor* AttackerActor = Attacker.Get();
    const AActor* Target = FindMoveTarget();
    if (nullptr == AttackerActor || nullptr == Target)
    {
        return ProjectileData->LifeTimeBySide.Front;
    }

    const FVector ToTarget = Target->GetActorLocation() - AttackerActor->GetActorLocation();
    const double TargetYaw = FMath::FindDeltaAngleDegrees(AttackerActor->GetActorRotation().Yaw, ToTarget.Rotation().Yaw);
    return ProjectileData->LifeTimeBySide.Select(TargetYaw);
}

void AROPProjectileBase::CreateEffect()
{
    if (nullptr == ProjectileData->Effect || NM_DedicatedServer == GetNetMode())
    {
        return;
    }

    // User 값을 넣은 뒤에 켬
    EffectComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(ProjectileData->Effect, VisualRoot, NAME_None,
        ProjectileData->EffectOffset, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, false);
    if (nullptr == EffectComponent)
    {
        return;
    }

    for (const TPair<FName, float>& Parameter : ProjectileData->EffectFloatParameters)
    {
        EffectComponent->SetVariableFloat(Parameter.Key, Parameter.Value);
    }
    EffectComponent->Activate(true);

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Effect : %s (Data : %s, Location : %s)"),
            HasAuthority() ? TEXT("Server") : TEXT("Client"), *GetNameSafe(ProjectileData), *GetActorLocation().ToCompactString());
    }
}

void AROPProjectileBase::RemoveEffect()
{
    if (nullptr == EffectComponent)
    {
        return;
    }

    // 자식으로 이어질 때는 자식 이펙트가 나타나는 동안 잠깐 남겨 둠 (깜빡임 방지)
    constexpr float ChildEffectBlendTime = 0.15f;
    if (ProjectileData && ProjectileData->ChildData)
    {
        GetWorldTimerManager().SetTimer(EffectTimerHandle, this, &ThisClass::DestroyEffect, ChildEffectBlendTime, false);
        return;
    }

    DestroyEffect();
}

void AROPProjectileBase::DestroyEffect()
{
    if (EffectComponent)
    {
        EffectComponent->DestroyComponent();
        EffectComponent = nullptr;
    }
}

void AROPProjectileBase::CreateMesh()
{
    if (nullptr == ProjectileData->Mesh || NM_DedicatedServer == GetNetMode())
    {
        return;
    }

    // 판정은 서버가 도형으로 따로 하므로 충돌은 끔
    MeshComponent = NewObject<UStaticMeshComponent>(this);
    MeshComponent->SetStaticMesh(ProjectileData->Mesh);
    MeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    MeshComponent->SetGenerateOverlapEvents(false);
    MeshComponent->SetupAttachment(VisualRoot);
    MeshComponent->SetRelativeTransform(ProjectileData->MeshTransform);
    MeshComponent->RegisterComponent();

    if (ProjectileData->MeshRotationRate.IsNearlyZero())
    {
        return;
    }

    URotatingMovementComponent* RotatingMovement = NewObject<URotatingMovementComponent>(this);
    RotatingMovement->SetUpdatedComponent(MeshComponent);
    RotatingMovement->RotationRate = ProjectileData->MeshRotationRate;
    RotatingMovement->RegisterComponent();
}

void AROPProjectileBase::HideMesh()
{
    // 액터가 곧 사라지므로 숨기기만 함
    if (MeshComponent)
    {
        MeshComponent->SetVisibility(false);
    }
}

void AROPProjectileBase::OnRep_Exploded()
{
    if (bExploded)
    {
        MovementComponent->StopMove();
        RemoveEffect();
        HideMesh();
        StopMoveSound();
        PlayExplodeEffect();
    }
}

void AROPProjectileBase::PlayExplodeEffect() const
{
    if (false == bPlayExplodeEffect || nullptr == ProjectileData || NM_DedicatedServer == GetNetMode())
    {
        return;
    }

    if (ProjectileData->ExplodeSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, ProjectileData->ExplodeSound, GetActorLocation());
    }

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Explode Sound : %s (Data : %s)"), *GetNameSafe(ProjectileData->ExplodeSound), *GetNameSafe(ProjectileData));
    }

    if (nullptr == ProjectileData->ExplodeEffect)
    {
        return;
    }

    // User 값을 넣은 뒤에 켬
    UNiagaraComponent* ExplodeComponent = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ProjectileData->ExplodeEffect,
        GetActorTransform().TransformPosition(ProjectileData->EffectOffset), GetActorRotation(), FVector::OneVector, true, false);
    if (nullptr == ExplodeComponent)
    {
        return;
    }

    for (const TPair<FName, float>& Parameter : ProjectileData->ExplodeEffectFloatParameters)
    {
        ExplodeComponent->SetVariableFloat(Parameter.Key, Parameter.Value);
    }
    ExplodeComponent->Activate(true);

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Explode Effect : %s (Data : %s, Location : %s)"),
            HasAuthority() ? TEXT("Server") : TEXT("Client"), *GetNameSafe(ProjectileData), *GetActorLocation().ToCompactString());
    }
}

void AROPProjectileBase::PlayMoveSound()
{
    if (nullptr == ProjectileData->MoveSound || NM_DedicatedServer == GetNetMode())
    {
        return;
    }

    MoveSoundComponent = UGameplayStatics::SpawnSoundAttached(ProjectileData->MoveSound, GetRootComponent(), NAME_None,
        FVector::ZeroVector, EAttachLocation::KeepRelativeOffset, true);
}

void AROPProjectileBase::StopMoveSound()
{
    if (MoveSoundComponent)
    {
        // 뚝 끊기지 않게 짧게 줄임
        constexpr float MoveSoundFadeOutTime = 0.1f;
        MoveSoundComponent->FadeOut(MoveSoundFadeOutTime, 0.0f);
        MoveSoundComponent = nullptr;
    }
}

void AROPProjectileBase::Explode(const TCHAR* Reason)
{
    if (bExploded)
    {
        return;
    }

    // 끝났다는 값과 함께 전달되도록 먼저 켬
    bPlayExplodeEffect = true;
    FinishProjectile(Reason);
    PlayExplodeEffect();

    for (const FROPProjectileHitInfo& HitInfo : ProjectileData->HitInfos)
    {
        if (EROPProjectileHitTiming::Explode == HitInfo.Timing)
        {
            ApplyHitInfo(HitInfo, GetActorTransform());
        }
    }

    SpawnChild();
}

void AROPProjectileBase::CheckOverlap()
{
    if (bExploded || nullptr == ProjectileData)
    {
        return;
    }

    bool bExplodeByHit = false;
    for (const FROPProjectileHitInfo& HitInfo : ProjectileData->HitInfos)
    {
        if (EROPProjectileHitTiming::Explode == HitInfo.Timing || false == ApplyHitInfo(HitInfo, PrevTransform))
        {
            continue;
        }

        // 직격은 항상 터짐
        if (EROPProjectileHitTiming::Direct == HitInfo.Timing || ProjectileData->bExplodeOnCharacterHit)
        {
            bExplodeByHit = true;
        }
    }

    if (bExplodeByHit)
    {
        Explode(TEXT("CharacterHit"));
        return;
    }

    // 닿으면 터지기만 함 -> 데미지는 폭발 판정이 줌
    FVector ContactLocation;
    if (ProjectileData->ExplodeContactRadius > 0.0f && FindContact(ContactLocation))
    {
        SetActorLocation(ContactLocation);
        Explode(TEXT("Contact"));
    }
}

bool AROPProjectileBase::FindContact(FVector& OutLocation) const
{
    FROPProjectileShape Shape;
    Shape.ShapeType = EROPHitCheckShapeType::Sphere;
    Shape.SphereRadius = ProjectileData->ExplodeContactRadius;

    const FROPHitCheckWorldShape FromShape = Shape.BuildWorldShape(PrevTransform);
    const FROPHitCheckWorldShape WorldShape = Shape.BuildWorldShape(GetActorTransform());

    bool bContact = false;
    float FirstSweepTime = 1.0f;
    for (TActorIterator<AROPCharacterBase> It(GetWorld()); It; ++It)
    {
        UROPHurtboxComponent* Hurtbox = ROPHitTarget::GetHittableHurtbox(Attacker.Get(), AttackerTeam, *It, true);
        if (nullptr == Hurtbox)
        {
            continue;
        }

        TArray<FROPHurtboxWorldShape> HurtboxShapes;
        Hurtbox->GetWorldShapes(HurtboxShapes);

        // 벽 너머의 캐릭터는 제외
        FROPHurtboxQueryHit QueryHit;
        FHitResult BlockHit;
        if (false == ROPHitCheck::QueryHurtbox(WorldShape, &FromShape, HurtboxShapes, QueryHit)
            || ROPHitTarget::IsBlockedByWall(GetWorld(), PrevTransform.GetLocation(), QueryHit.ImpactPoint, Attacker.Get(), *It, BlockHit))
        {
            continue;
        }

        bContact = true;
        FirstSweepTime = FMath::Min(FirstSweepTime, QueryHit.SweepTime);
    }

    OutLocation = FMath::Lerp(PrevTransform.GetLocation(), GetActorLocation(), FMath::Clamp(FirstSweepTime, 0.0f, 1.0f));
    return bContact;
}

bool AROPProjectileBase::ApplyHitInfo(const FROPProjectileHitInfo& HitInfo, const FTransform& FromTransform)
{
    UWorld* World = GetWorld();
    const UROPSkillHitSubsystem* SkillHitSubsystem = UROPSkillHitSubsystem::Get(this);
    const FROPSkillHitRow* SkillHitRow = SkillHitSubsystem ? SkillHitSubsystem->FindSkillHitRow(HitInfo.SkillHitRowName) : nullptr;
    if (nullptr == World || nullptr == SkillHitRow)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Projectile : skill hit row not found (%s, Data : %s)"),
            *HitInfo.SkillHitRowName.ToString(), *GetNameSafe(ProjectileData));
        return false;
    }

    if (false == ROPHitTarget::CanHitOpponent(SkillHitRow))
    {
        return false;
    }

    const bool bDebug = IsProjectileDebugEnabled();
    const bool bDirect = (EROPProjectileHitTiming::Direct == HitInfo.Timing);
    const bool bOverlap = (EROPProjectileHitTiming::Explode != HitInfo.Timing);  // 날아가며 닿는 판정 (겹침, 직격)
    const double Now = World->GetTimeSeconds();

    // 공격이 날아온 위치 (폭발은 지금 위치와 같음)
    const FVector AttackOrigin = FromTransform.GetLocation();

    // 가드 / 피격 / 넉백 방향의 기준 : 날아가는 투사체는 날아온 쪽으로 멀리 둠
    // -> 방어 유예 중에 대상이 조금 움직여도 앞뒤가 뒤집히지 않음 (벽 검사는 AttackOrigin 그대로)
    constexpr float DirectionOriginDistance = 1000.0f;
    FVector DirectionOrigin = AttackOrigin;
    const AActor* AttackerActor = Attacker.Get();
    if (ProjectileData->bUseAttackerDirection && AttackerActor)
    {
        DirectionOrigin = AttackerActor->GetActorLocation();
    }
    else if (ProjectileData->MoveInfo.IsMoving())
    {
        // 생성된 직후에는 아직 움직이지 않았으므로 출발 방향 사용
        FVector MoveDirection = (GetActorLocation() - AttackOrigin).GetSafeNormal();
        if (MoveDirection.IsNearlyZero())
        {
            MoveDirection = MovementComponent->Velocity.GetSafeNormal();
        }

        DirectionOrigin -= MoveDirection * DirectionOriginDistance;
    }

    // 1. 판정 도형 (겹침 판정은 지난 틱 도형에서 Sweep -> 빠르게 날아도 건너뛰지 않음, Box는 Sweep 없음)
    TArray<FROPHitCheckWorldShape> WorldShapes;
    TArray<FROPHitCheckWorldShape> FromShapes;
    for (const FROPProjectileShape& Shape : HitInfo.Shapes)
    {
        WorldShapes.Add(Shape.BuildWorldShape(GetActorTransform()));
        FromShapes.Add(Shape.BuildWorldShape(FromTransform));

        if (bDebug)
        {
            ROPHitCheck::DrawShape(World, WorldShapes.Last(), FColor::Red, bOverlap ? 0.0f : 1.0f);
        }
    }

    // 2. 맞은 대상을 먼저 모음 (데미지를 적용하는 도중 액터 목록이 바뀔 수 있음)
    TArray<FROPHitResult> HitResults;

    float FirstSweepTime = TNumericLimits<float>::Max();

    for (TActorIterator<AROPCharacterBase> It(World); It; ++It)
    {
        AActor* Target = *It;
        if (bOverlap && false == CanOverlapHit(HitInfo, Target, Now))
        {
            continue;
        }

        UROPHurtboxComponent* Hurtbox = ROPHitTarget::GetHittableHurtbox(Attacker.Get(), AttackerTeam, Target, true);
        if (nullptr == Hurtbox)
        {
            continue;
        }

        TArray<FROPHurtboxWorldShape> HurtboxShapes;
        Hurtbox->GetWorldShapes(HurtboxShapes);

        // 도형이 여러 개여도 대상당 1회 -> 앞 도형 우선
        FROPHurtboxQueryHit QueryHit;
        bool bHit = false;
        for (int32 Index = 0; Index < WorldShapes.Num() && false == bHit; ++Index)
        {
            bHit = ROPHitCheck::QueryHurtbox(WorldShapes[Index], bOverlap ? &FromShapes[Index] : nullptr, HurtboxShapes, QueryHit);
        }
        if (false == bHit)
        {
            continue;
        }

        const TCHAR* InvulnerableReason = nullptr;
        if (ROPHitTarget::IsTargetInvulnerable(Target, SkillHitRow, InvulnerableReason))
        {
            if (bDebug)
            {
                UE_LOG(LogROPAbility, Log, TEXT("Projectile Dodged : %s -> %s (Row : %s, Reason : %s)"),
                    *GetNameSafe(Attacker.Get()), *GetNameSafe(Target), *HitInfo.SkillHitRowName.ToString(), InvulnerableReason);
            }

            // 직격은 한 번 피하면 이 투사체에는 다시 맞지 않음 (횟수 0 = 맞은 것은 아님)
            if (bDirect)
            {
                OverlapHitRecords.FindOrAdd(Target);
            }

            continue;
        }

        FHitResult BlockHit;
        const FVector OcclusionStart = AttackOrigin + FVector::UpVector * ProjectileData->OcclusionStartHeight;
        if (ProjectileData->bCheckOcclusion && ROPHitTarget::IsBlockedByWall(World, OcclusionStart, QueryHit.ImpactPoint, Attacker.Get(), Target, BlockHit))
        {
            if (bDebug)
            {
                UE_LOG(LogROPAbility, Log, TEXT("Projectile Blocked : %s -> %s (Row : %s, Blocker : %s)"),
                    *GetNameSafe(Attacker.Get()), *GetNameSafe(Target), *HitInfo.SkillHitRowName.ToString(), *GetNameSafe(BlockHit.GetActor()));
            }
            continue;
        }

        // 직격 : 가장 먼저 닿은 대상만 남김
        if (bDirect)
        {
            if (QueryHit.SweepTime >= FirstSweepTime)
            {
                continue;
            }
            FirstSweepTime = QueryHit.SweepTime;
            HitResults.Reset();
        }

        FROPHitResult& HitResult = HitResults.AddDefaulted_GetRef();
        HitResult.SetFromQueryHit(QueryHit);
        HitResult.Target = Target;
        HitResult.Attacker = Attacker;
        HitResult.bMonsterProjectile = bMonsterAttacker;
        HitResult.ProjectileToughPower = ToughPower;
        HitResult.ProjectileOrigin = DirectionOrigin;
        HitResult.TargetTransform = Target->GetActorTransform();
        HitResult.HitServerTime = Now;
        HitResult.SkillHitRowName = HitInfo.SkillHitRowName;

        ROPHitTarget::SetHitZone(HitResult, Hurtbox);

        // 피격 방향 : 폭발 중심 쪽에서 맞은 것으로 봄
        const FVector DirectionToAttack = (EROPHitDirectionBasis::HitPosition == SkillHitRow->HitDirectionBasis)
            ? HitResult.ImpactPoint - HitResult.TargetTransform.GetLocation()
            : FVector::ZeroVector;
        ROPHitTarget::SetHitDirection(HitResult, SkillHitRow->HitDirectionBasis, DirectionToAttack, DirectionOrigin);
    }

    // 3. 전달
    for (const FROPHitResult& HitResult : HitResults)
    {
        if (bOverlap)
        {
            AActor* HitTarget = HitResult.Target.Get();

            // 함께 쏜 투사체가 방금 맞힌 대상 -> 데미지 없이 닿은 것으로만 처리
            if (IsSharedHitIgnored(HitInfo, HitTarget, Now))
            {
                if (bDebug)
                {
                    UE_LOG(LogROPAbility, Log, TEXT("Projectile Shared Hit Ignored : %s -> %s (Data : %s)"),
                        *GetNameSafe(HitResult.Attacker.Get()), *GetNameSafe(HitTarget), *GetNameSafe(ProjectileData));
                }
                continue;
            }

            FOverlapHitRecord& Record = OverlapHitRecords.FindOrAdd(HitTarget);
            Record.LastHitTime = Now;
            ++Record.HitCount;
        }

        if (bDebug)
        {
            UE_LOG(LogROPAbility, Log, TEXT("Projectile Hit : %s -> %s (Bone : %s, Row : %s, Data : %s)"),
                *GetNameSafe(HitResult.Attacker.Get()), *GetNameSafe(HitResult.Target.Get()), *HitResult.HitBone.ToString(),
                *HitResult.SkillHitRowName.ToString(), *GetNameSafe(ProjectileData));
        }

        DeliverHit(HitResult, SkillHitRow);
    }

    return false == HitResults.IsEmpty();
}

bool AROPProjectileBase::CanOverlapHit(const FROPProjectileHitInfo& HitInfo, AActor* Target, double Now) const
{
    const FOverlapHitRecord* Record = OverlapHitRecords.Find(Target);
    if (nullptr == Record)
    {
        return true;
    }

    // 다단 히트가 아니면 한 번만
    if (HitInfo.HitInterval <= 0.0f)
    {
        return false;
    }

    // 최대 횟수 (0 = 제한 없음)
    if (HitInfo.MaxHitCount > 0 && Record->HitCount >= HitInfo.MaxHitCount)
    {
        return false;
    }

    return Now - Record->LastHitTime >= HitInfo.HitInterval;
}

bool AROPProjectileBase::IsSharedHitIgnored(const FROPProjectileHitInfo& HitInfo, AActor* Target, double Now) const
{
    if (HitInfo.SharedHitIgnoreTime <= 0.0f)
    {
        return false;
    }

    // 끝난 투사체도 기록을 볼 수 있게 잠시 남아 있음 (FinishProjectile)
    for (TActorIterator<AROPProjectileBase> It(GetWorld()); It; ++It)
    {
        const AROPProjectileBase* Other = *It;
        if (this == Other || Attacker != Other->Attacker || ProjectileData != Other->ProjectileData)
        {
            continue;
        }

        const FOverlapHitRecord* Record = Other->OverlapHitRecords.Find(Target);
        if (Record && Record->HitCount > 0 && Now - Record->LastHitTime < HitInfo.SharedHitIgnoreTime)
        {
            return true;
        }
    }

    return false;
}

FGameplayEffectSpecHandle AROPProjectileBase::MakeDamageSpec(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const
{
    const float Damage = ROPHitDamage::CalculateHitDamage(AttackPower, HitResult, SkillHitRow);
    if (Damage <= 0.0f || false == DamageSpecTemplate.IsValid())
    {
        return FGameplayEffectSpecHandle();
    }

    FGameplayEffectSpecHandle SpecHandle(new FGameplayEffectSpec(*DamageSpecTemplate.Data.Get()));
    ROPHitDamage::SetDamageToSpec(*SpecHandle.Data.Get(), Damage, SkillHitRow);
    return SpecHandle;
}

void AROPProjectileBase::DeliverHit(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const
{
    AActor* Target = HitResult.Target.Get();
    if (nullptr == Target)
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = MakeDamageSpec(HitResult, SkillHitRow);

    // 플레이어 : 회피/가드 판정 뒤 확정
    if (UROPPendingHitComponent* PendingHit = Target->FindComponentByClass<UROPPendingHitComponent>())
    {
        PendingHit->AddPendingHit(SpecHandle, HitResult, SkillHitRow);
        return;
    }

    // 몬스터 : 바로 적용 (무기 튕김, 근접 버프 소모, 표식은 투사체에 없음)
    UROPGA_ComboAttackBase::ApplyHitDamageSpec(SpecHandle, Target);
    UROPGA_HitReact::SendHitReactEvent(HitResult, SkillHitRow);
}

void AROPProjectileBase::OnLifeTimeEnd()
{
    Explode(TEXT("LifeTime"));
}

void AROPProjectileBase::RemoveProjectile(const TCHAR* Reason)
{
    FinishProjectile(Reason);
}

bool AROPProjectileBase::FinishProjectile(const TCHAR* Reason)
{
    if (bExploded)
    {
        return false;
    }

    bExploded = true;
    GetWorldTimerManager().ClearTimer(LifeTimerHandle);
    SetActorTickEnabled(false);
    MovementComponent->StopMove();

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile End : %s (Data : %s, Reason : %s, HitTargets : %d, Moved : %.0f, Location : %s)"),
            *GetNameSafe(Attacker.Get()), *GetNameSafe(ProjectileData), Reason, OverlapHitRecords.Num(), MovedDistance, *GetActorLocation().ToCompactString());
    }

    // 클라이언트에 바로 알림
    ForceNetUpdate();
    RemoveEffect();
    HideMesh();
    StopMoveSound();

    // 방어 유예로 늦게 확정되는 데미지가 이 액터를 가해 액터로 쓰므로 잠시 남겨 둠
    // 함께 쏜 투사체가 맞은 기록을 보는 시간(SharedHitIgnoreTime)이 더 길면 그만큼 남김
    float RemainTime = 1.0f;
    for (const FROPProjectileHitInfo& HitInfo : ProjectileData->HitInfos)
    {
        RemainTime = FMath::Max(RemainTime, HitInfo.SharedHitIgnoreTime);
    }
    SetLifeSpan(RemainTime);
    return true;
}

void AROPProjectileBase::SpawnChild()
{
    // 공격자가 사라졌으면 만들지 않음
    if (nullptr == ProjectileData->ChildData || false == Attacker.IsValid())
    {
        return;
    }

    FROPProjectileLaunchParams Params;
    Params.Data = ProjectileData->ChildData;
    Params.Attacker = Attacker.Get();
    Params.Target = TargetActor.Get();
    Params.DamageEffectClass = DamageEffectClass;
    Params.SpawnTransform = GetActorTransform();
    Params.bFindNearestTarget = bFindNearestTarget;
    Params.ToughPower = ToughPower;
    Params.AttackPower = AttackPower;

    // 맞은 기록을 이어받음 -> 바뀌는 순간 바로 다시 맞지 않게
    if (AROPProjectileBase* Child = SpawnProjectile(Params))
    {
        Child->OverlapHitRecords = OverlapHitRecords;
    }
}

void AROPProjectileBase::CheckMoveEnd()
{
    if (bExploded || false == ProjectileData->MoveInfo.IsMoving())
    {
        return;
    }

    const FVector PrevLocation = PrevTransform.GetLocation();
    const FVector Move = GetActorLocation() - PrevLocation;
    if (Move.IsNearlyZero())
    {
        return;
    }

    MovedDistance += Move.Size();

    // 벽
    FHitResult BlockHit;
    const FVector CheckEnd = GetActorLocation() + Move.GetSafeNormal() * ProjectileData->MoveInfo.WallCheckDistance;
    if (ROPHitTarget::IsBlockedByWall(GetWorld(), PrevLocation, CheckEnd, Attacker.Get(), this, BlockHit))
    {
        // 빠르면 벽 안쪽까지 들어가 있음 -> 닿은 자리에서 터짐
        SetActorLocation(BlockHit.ImpactPoint);
        Explode(TEXT("Wall"));
        return;
    }

    // 최대 거리
    const float MaxDistance = ProjectileData->MoveInfo.MaxDistance;
    if (MaxDistance > 0.0f && MovedDistance >= MaxDistance)
    {
        Explode(TEXT("MaxDistance"));
    }
}

AActor* AROPProjectileBase::FindMoveTarget() const
{
    AActor* Target = TargetActor.Get();
    if (nullptr != Target && false == UROPGameplayFunctionLibrary::IsDownedOrDead(Target))
    {
        return Target;
    }

    if (false == bFindNearestTarget)
    {
        return nullptr;
    }

    AActor* BestTarget = nullptr;
    double BestDistSq = TNumericLimits<double>::Max();

    for (TActorIterator<AROPCharacterBase> It(GetWorld()); It; ++It)
    {
        if (nullptr == ROPHitTarget::GetHittableHurtbox(Attacker.Get(), AttackerTeam, *It, true))
        {
            continue;
        }

        const double DistSq = FVector::DistSquared(It->GetActorLocation(), GetActorLocation());
        if (DistSq < BestDistSq)
        {
            BestDistSq = DistSq;
            BestTarget = *It;
        }
    }

    return BestTarget;
}
