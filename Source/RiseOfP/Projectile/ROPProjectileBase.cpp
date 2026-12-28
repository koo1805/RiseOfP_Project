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

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Components/SceneComponent.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GameplayEffect.h>
#include <HAL/IConsoleManager.h>
#include <TimerManager.h>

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

    bReplicates = false;

    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent")));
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
	
    if (nullptr == ProjectileData)
    {
        Destroy();
        return;
    }

    const float LifeTime = FMath::Max(ProjectileData->LifeTime, 0.01f);
    GetWorldTimerManager().SetTimer(LifeTimerHandle, this, &ThisClass::Explode, LifeTime, false);

    PrevTransform = GetActorTransform();

    const bool bHasOverlapHit = ProjectileData->HitInfos.ContainsByPredicate([](const FROPProjectileHitInfo& HitInfo)
        {
            return EROPProjectileHitTiming::Overlap == HitInfo.Timing;
        });
    SetActorTickEnabled(bHasOverlapHit);

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Spawn : %s (Data : %s, LifeTime : %.2f, Location : %s, Yaw : %.1f)"),
            *GetNameSafe(Attacker.Get()), *GetNameSafe(ProjectileData), LifeTime, *GetActorLocation().ToCompactString(), GetActorRotation().Yaw);
    }
}

void AROPProjectileBase::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    CheckOverlap();
    PrevTransform = GetActorTransform();
}

void AROPProjectileBase::InitProjectile(const FROPProjectileLaunchParams& Params)
{
    ProjectileData = Params.Data;
    Attacker = Params.Attacker;
    AttackerTeam = FGenericTeamId::GetTeamIdentifier(Params.Attacker);

    UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Params.Attacker);
    if (nullptr == AttackerASC)
    {
        return;
    }

    bMonsterAttacker = (nullptr != AttackerASC->GetSet<UROPAttributeSetMonster>());

    // 속성은 히트 데이터에 속성 타입이 있을 때만 계산에 들어감
    AttackPower.Physical = AttackerASC->GetNumericAttribute(UROPAttributeSetCommon::GetAttackPowerAttribute());
    AttackPower.Element = AttackPower.Physical;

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

void AROPProjectileBase::Explode()
{
    if (bExploded)
    {
        return;
    }

    bExploded = true;
    GetWorldTimerManager().ClearTimer(LifeTimerHandle);
    SetActorTickEnabled(false);

    if (IsProjectileDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Projectile Explode : %s (Data : %s, HitTargets : %d)"), *GetNameSafe(Attacker.Get()), *GetNameSafe(ProjectileData), OverlapHitRecords.Num());
    }

    for (const FROPProjectileHitInfo& HitInfo : ProjectileData->HitInfos)
    {
        if (EROPProjectileHitTiming::Explode == HitInfo.Timing)
        {
            ApplyHitInfo(HitInfo, GetActorTransform());
        }
    }

    // 방어 유예로 늦게 확정되는 데미지가 이 액터를 가해 액터로 쓰므로 잠시 남겨 둠
    SetLifeSpan(1.0f);
}

void AROPProjectileBase::CheckOverlap()
{
    if (bExploded || nullptr == ProjectileData)
    {
        return;
    }

    bool bAnyHit = false;
    for (const FROPProjectileHitInfo& HitInfo : ProjectileData->HitInfos)
    {
        if (EROPProjectileHitTiming::Overlap == HitInfo.Timing && ApplyHitInfo(HitInfo, PrevTransform))
        {
            bAnyHit = true;
        }
    }

    if (bAnyHit && ProjectileData->bExplodeOnCharacterHit)
    {
        Explode();
    }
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
    const bool bOverlap = (EROPProjectileHitTiming::Overlap == HitInfo.Timing);
    const double Now = World->GetTimeSeconds();

    // 공격이 날아온 위치 (폭발은 지금 위치와 같음)
    const FVector AttackOrigin = FromTransform.GetLocation();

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

        FROPHitResult& HitResult = HitResults.AddDefaulted_GetRef();
        HitResult.SetFromQueryHit(QueryHit);
        HitResult.Target = Target;
        HitResult.Attacker = Attacker;
        HitResult.bMonsterProjectile = bMonsterAttacker;
        HitResult.ProjectileOrigin = AttackOrigin;
        HitResult.TargetTransform = Target->GetActorTransform();
        HitResult.HitServerTime = Now;
        HitResult.SkillHitRowName = HitInfo.SkillHitRowName;

        ROPHitTarget::SetHitZone(HitResult, Hurtbox);

        // 피격 방향 : 폭발 중심 쪽에서 맞은 것으로 봄
        const FVector DirectionToAttack = (EROPHitDirectionBasis::HitPosition == SkillHitRow->HitDirectionBasis)
            ? HitResult.ImpactPoint - HitResult.TargetTransform.GetLocation()
            : FVector::ZeroVector;
        ROPHitTarget::SetHitDirection(HitResult, SkillHitRow->HitDirectionBasis, DirectionToAttack, AttackOrigin);

        if (bOverlap)
        {
            FOverlapHitRecord& Record = OverlapHitRecords.FindOrAdd(Target);
            Record.LastHitTime = Now;
            ++Record.HitCount;
        }
    }

    // 3. 전달
    for (const FROPHitResult& HitResult : HitResults)
    {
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