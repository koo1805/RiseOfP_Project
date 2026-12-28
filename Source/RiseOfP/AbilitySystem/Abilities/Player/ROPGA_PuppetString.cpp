// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PuppetString.h"
#include <AbilitySystemBlueprintLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Abilities/Tasks/AbilityTask_WaitDelay.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <AbilitySystem/Defines/ROPPlayerComboStructs.h>
#include <AbilitySystem/ROPHitTarget.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include <Character/Defines/ROPHurtboxQuery.h>
#include <Character/Interface/ROPTargetLockInterface.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/ROPCharacterBase.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <Data/SkillHit/ROPSkillHitSubsystem.h>
#include <Engine/GameInstance.h>
#include <Engine/HitResult.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GenericTeamAgentInterface.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <LegionArm/ROPLegionArm_PuppetString.h>

void UROPGA_PuppetString::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    /* 첫 동작을 시작하면서 연결 조건을 보므로 그 전에 비운다 */
    bWireHit = false;
    PendingWireHit = FROPHitResult();

    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (!IsActive())
    {
        return;
    }

    /* 한 번의 발동에서 다시 쏠 수 있으므로 한 번만 받고 끝내지 않는다 */
    if (UAbilityTask_WaitGameplayEvent* LaunchTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_LegionArm_LaunchWire, nullptr, false, true))
    {
        LaunchTask->EventReceived.AddDynamic(this, &ThisClass::OnLaunchWireEvent);
        LaunchTask->ReadyForActivation();
    }
}

bool UROPGA_PuppetString::IsServerDecidedLink(const FROPComboLink& Link) const
{
    return Link.Extension.GetPtr<FROPWireHitComboLinkExtension>() != nullptr;
}

bool UROPGA_PuppetString::CheckServerLinkCondition(const FROPComboLink& Link) const
{
    return !IsServerDecidedLink(Link) || bWireHit;
}

void UROPGA_PuppetString::OnLaunchWireEvent(FGameplayEventData Payload)
{
    AROPLegionArm_PuppetString* Arm = GetPuppetStringArm();
    if (!Arm)
    {
        return;
    }

    FVector EndLocation;
    FROPHitResult WireHit;
    const bool bHit = TraceWire(*Arm, ResolveWireDirection(*Arm), EndLocation, WireHit);
    Arm->LaunchWire(EndLocation, WireHit.Target.Get(), CanPullTarget(WireHit.Target.Get()));

    if (!HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    ConsumeLegionGauge();

    UE_LOG(LogROPAbility, Verbose, TEXT("Launch Wire : %s -> %s"), *GetNameSafe(GetAvatarActorFromActorInfo()), bHit ? *GetNameSafe(WireHit.Target.Get()) : TEXT("miss"));

    bWireHit = bHit;
    PendingWireHit = WireHit;
    if (!bHit)
    {
        return;
    }

    /* 다음 동작을 지금 정해 알린다. 갈고리가 닿을 때까지 기다리면 지연이 있는 클라이언트가 실패 동작으로 먼저 넘어간다 */
    TryCommitFollowUp(false);

    if (UAbilityTask_WaitDelay* ArriveTask = UAbilityTask_WaitDelay::WaitDelay(this, Arm->GetFireDuration()))
    {
        ArriveTask->OnFinish.AddDynamic(this, &ThisClass::OnWireArrived);
        ArriveTask->ReadyForActivation();
    }
}

void UROPGA_PuppetString::OnWireArrived()
{
    /* 이번에 맞은 결과는 쏠 때 이미 다음 동작에 반영했다. 남겨 두면 이어서 다시 쏠 때 쏘기도 전에 맞은 것으로 정해진다 */
    bWireHit = false;

    AActor* Avatar = GetAvatarActorFromActorInfo();
    AActor* Target = PendingWireHit.Target.Get();
    const UGameInstance* GameInstance = GetWorld()->GetGameInstance();
    const UROPSkillHitSubsystem* SkillHitSubsystem = GameInstance ? GameInstance->GetSubsystem<UROPSkillHitSubsystem>() : nullptr;
    const FROPSkillHitRow* SkillHitRow = SkillHitSubsystem ? SkillHitSubsystem->FindSkillHitRow(WireHitRowName) : nullptr;
    if (!Avatar || !SkillHitRow)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Wire hit row not found : %s"), *WireHitRowName.ToString());
        return;
    }

    /* 날아가는 동안 죽었거나 무적이 됐으면 피해가 없다 */
    const TCHAR* InvulnerableReason = nullptr;
    if (!ROPHitTarget::GetHittableHurtbox(Avatar, FGenericTeamId::GetTeamIdentifier(Avatar), Target, true)
        || ROPHitTarget::IsTargetInvulnerable(Target, SkillHitRow, InvulnerableReason))
    {
        return;
    }

    /* 그동안 대상이 움직인 만큼 맞은 자리도 옮긴다 */
    const FVector LocalImpact = PendingWireHit.TargetTransform.InverseTransformPosition(PendingWireHit.ImpactPoint);
    PendingWireHit.TargetTransform = Target->GetActorTransform();
    PendingWireHit.ImpactPoint = PendingWireHit.TargetTransform.TransformPosition(LocalImpact);
    PendingWireHit.HitServerTime = GetWorld()->GetTimeSeconds();
    ROPHitTarget::SetHitDirection(PendingWireHit, SkillHitRow->HitDirectionBasis, PendingWireHit.DirectionToAttack, Avatar->GetActorLocation());

    ApplyHitDamage(PendingWireHit, SkillHitRow);

    /* 피해로 죽었으면 끌어오지 않는다. 그동안 다른 사람이 먼저 끌고 갔으면 피해만 준다 */
    if (CanPullTarget(Target))
    {
        FGameplayEventData PullData;
        PullData.EventTag = ROPGameplayTags::Event_Character_WirePulled;
        PullData.Instigator = Avatar;
        PullData.Target = Target;
        PullData.OptionalObject = GetPuppetStringArm();
        UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(Target, PullData.EventTag, PullData);
    }
}

bool UROPGA_PuppetString::CanPullTarget(const AActor* Target)
{
    const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(Target);
    const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);

    /* 넘어져 있는 몬스터를 끌면 누운 채로 끌려오지 않고 갑자기 일어선 자세가 된다 */
    return Monster && TargetASC && Monster->CanBeWirePulled() && !Monster->IsDownedOrDead()
        && !TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Hit_WirePulled)
        && !TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Reaction_Down);
}

AROPLegionArm_PuppetString* UROPGA_PuppetString::GetPuppetStringArm() const
{
    const UROPEquipmentActorComponent* Equipment = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(GetAvatarActorFromActorInfo());
    return Equipment ? Cast<AROPLegionArm_PuppetString>(Equipment->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_LegionArm)) : nullptr;
}

FVector UROPGA_PuppetString::ResolveWireDirection(const AROPLegionArm_PuppetString& Arm) const
{
    const AActor* Avatar = GetAvatarActorFromActorInfo();
    const UROPTargetLockComponent* TargetLock = UROPGameplayFunctionLibrary::GetTargetLockComponent(Avatar);
    if (TargetLock)
    {
        const AActor* AimTarget = TargetLock->GetLockedTarget();
        if (!IsValid(AimTarget))
        {
            AimTarget = TargetLock->FindNearestTargetInFront(Arm.GetMaxWireDistance(), AimAssistHalfAngle);
        }

        if (const IROPTargetLockInterface* TargetInterface = Cast<IROPTargetLockInterface>(AimTarget))
        {
            return (TargetInterface->GetTargetLockLocation() - Arm.GetMuzzleLocation()).GetSafeNormal();
        }
    }

    return Avatar->GetActorForwardVector();
}

bool UROPGA_PuppetString::TraceWire(const AROPLegionArm_PuppetString& Arm, const FVector& Direction, FVector& OutEndLocation, FROPHitResult& OutHit) const
{
    UWorld* World = GetWorld();
    AActor* Avatar = GetAvatarActorFromActorInfo();
    const FVector MuzzleLocation = Arm.GetMuzzleLocation();

    /* 1. 벽까지의 거리로 자른다 */
    OutEndLocation = MuzzleLocation + Direction * Arm.GetMaxWireDistance();
    FHitResult BlockHit;
    if (ROPHitTarget::IsBlockedByWall(World, MuzzleLocation, OutEndLocation, Avatar, nullptr, BlockHit))
    {
        OutEndLocation = BlockHit.ImpactPoint;
    }

    /* 2. 그 사이에서 가장 먼저 닿는 적 */
    FROPHitCheckWorldShape StartShape;
    StartShape.ShapeType = EROPHitCheckShapeType::Sphere;
    StartShape.Radius = WireRadius;
    StartShape.Center = StartShape.PointA = StartShape.PointB = MuzzleLocation;

    FROPHitCheckWorldShape EndShape = StartShape;
    EndShape.Center = EndShape.PointA = EndShape.PointB = OutEndLocation;

    const FGenericTeamId AvatarTeam = FGenericTeamId::GetTeamIdentifier(Avatar);
    const UROPHurtboxComponent* HitHurtbox = nullptr;

    for (TActorIterator<AROPCharacterBase> It(World); It; ++It)
    {
        UROPHurtboxComponent* Hurtbox = ROPHitTarget::GetHittableHurtbox(Avatar, AvatarTeam, *It, true);
        if (!Hurtbox)
        {
            continue;
        }

        TArray<FROPHurtboxWorldShape> HurtboxShapes;
        Hurtbox->GetWorldShapes(HurtboxShapes);

        FROPHurtboxQueryHit QueryHit;
        if (!ROPHitCheck::QueryHurtbox(EndShape, &StartShape, HurtboxShapes, QueryHit))
        {
            continue;
        }

        FROPHitResult Candidate;
        Candidate.SetFromQueryHit(QueryHit);
        if (HitHurtbox && Candidate.SweepTime >= OutHit.SweepTime)
        {
            continue;
        }

        HitHurtbox = Hurtbox;
        OutHit = Candidate;
        OutHit.Target = *It;
    }

    if (!HitHurtbox)
    {
        return false;
    }

    OutHit.Attacker = Avatar;
    OutHit.TargetTransform = OutHit.Target->GetActorTransform();
    OutHit.SkillHitRowName = WireHitRowName;
    ROPHitTarget::SetHitZone(OutHit, HitHurtbox);
    OutEndLocation = OutHit.ImpactPoint;

    return true;
}
