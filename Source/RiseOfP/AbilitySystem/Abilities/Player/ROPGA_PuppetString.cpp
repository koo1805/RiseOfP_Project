// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_PuppetString.h"
#include <AbilitySystemBlueprintLibrary.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Abilities/Tasks/AbilityTask_WaitDelay.h>
#include <Abilities/Tasks/AbilityTask_WaitGameplayEvent.h>
#include <AbilitySystem/Defines/ROPPlayerComboStructs.h>
#include <AbilitySystem/ROPHitTarget.h>
#include <AbilitySystem/Tasks/ROPAbilityTask_WireFly.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include <Character/Defines/ROPHurtboxQuery.h>
#include <Character/Interface/ROPTargetLockInterface.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Character/ROPCharacterBase.h>
#include <Components/CapsuleComponent.h>
#include <Data/ActionGroup/ROPActionSetData.h>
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

    /* 콤보 넘김과 같은 통로다. 넘김 태스크는 자기 이벤트만 처리한다 */
    OnClientEventReceived.AddUObject(this, &ThisClass::HandleClientEvent);

    /* 한 번의 발동에서 다시 쏠 수 있으므로 한 번만 받고 끝내지 않는다 */
    if (UAbilityTask_WaitGameplayEvent* LaunchTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ROPGameplayTags::Event_Ability_LegionArm_LaunchWire, nullptr, false, true))
    {
        LaunchTask->EventReceived.AddDynamic(this, &ThisClass::OnLaunchWireEvent);
        LaunchTask->ReadyForActivation();
    }
}

void UROPGA_PuppetString::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
    if (IsEndAbilityValid(Handle, ActorInfo))
    {
        ClearFly();
    }

    Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

bool UROPGA_PuppetString::IsServerDecidedLink(const FROPComboLink& Link) const
{
    return Link.Extension.GetPtr<FROPWireHitComboLinkExtension>() != nullptr;
}

bool UROPGA_PuppetString::CheckServerLinkCondition(const FROPComboLink& Link) const
{
    return !IsServerDecidedLink(Link) || bWireHit;
}

bool UROPGA_PuppetString::CanAdvanceToLink(const FROPComboLink& Link) const
{
    if (!Super::CanAdvanceToLink(Link))
    {
        return false;
    }

    if (Link.ApplyWindowTag != ROPGameplayTags::InputWindow_Apply_LegionArmHold)
    {
        return true;
    }

    /* 서버는 자기 판정으로, 조작 중인 클라이언트는 서버가 알려 온 결과로 본다 */
    if (HasAuthority(&CurrentActivationInfo))
    {
        return CheckServerLinkCondition(Link);
    }

    const FROPComboLink* ReceivedLink = GetReceivedFollowUpLink();
    return ReceivedLink && IsServerDecidedLink(*ReceivedLink) && PendingWireHit.Target.IsValid();
}

void UROPGA_PuppetString::OnInputWindowOpened(const FGameplayTag& WindowTag)
{
    Super::OnInputWindowOpened(WindowTag);

    if (WindowTag == ROPGameplayTags::InputWindow_Apply_LegionArmHold)
    {
        TryStartFly();
    }
}

void UROPGA_PuppetString::OnFollowUpReceived()
{
    Super::OnFollowUpReceived();

    TryStartFly();
}

void UROPGA_PuppetString::TryStartFly()
{
    const TArray<FROPComboLink>* Links = IsLocallyControlled() ? GetCurrentLinks() : nullptr;
    if (!Links || !IsInputWindowOpen(ROPGameplayTags::InputWindow_Apply_LegionArmHold))
    {
        return;
    }

    const FROPComboLink* FlyLink = Links->FindByPredicate([](const FROPComboLink& Link)
    {
        return Link.bEnabled && Link.ApplyWindowTag == ROPGameplayTags::InputWindow_Apply_LegionArmHold;
    });

    if (FlyLink && IsInputHeld(FlyLink->InputTag))
    {
        TryAdvance(*FlyLink);
    }
}

void UROPGA_PuppetString::OnComboAdvanced(const FName& NewAction)
{
    Super::OnComboAdvanced(NewAction);

    /* 이전 동작이 날아가기였으면 여기서 끝난다 */
    ClearFly();

    const FROPActionProperty_WireFly* WireFly = FindWireFly(NewAction);
    if (!WireFly)
    {
        return;
    }

    /* 갈고리가 닿아도 대상을 당기지 않는다 */
    if (AROPLegionArm_PuppetString* Arm = GetPuppetStringArm())
    {
        Arm->CancelPull();
    }

    PrepareFly(*WireFly);
}

const FROPActionProperty_WireFly* UROPGA_PuppetString::FindWireFly(const FName& ActionName) const
{
    const UROPActionSetData* ActionSet = FindActionSet(GetCurrentActorInfo());
    const FROPActionDefinition* Action = ActionSet ? ActionSet->FindAction(ActionName) : nullptr;
    return Action ? Action->GetProperty<FROPActionProperty_WireFly>() : nullptr;
}

void UROPGA_PuppetString::PrepareFly(const FROPActionProperty_WireFly& WireFly)
{
    if (!IsLocallyControlled())
    {
        if (UROPCharacterMovementComponent* Movement = GetROPMovement())
        {
            ServerFlyInputHandle = Movement->OnServerWireFlyInputStarted.AddUObject(this, &ThisClass::OnServerFlyInputStarted);
        }
        return;
    }

    const FROPWireFlyPayload FlyMove = MakeFlyMove(WireFly);
    FlyYaw = FlyMove.Yaw;
    FlyDistance = FlyMove.Distance;
    bHasFlyMove = true;

    if (!HasAuthority(&CurrentActivationInfo))
    {
        SendClientEventToServer(ROPGameplayTags::Event_Ability_LegionArm_WireFly, FInstancedStruct::Make(FlyMove));
    }

    /* 이 동작의 몽타주에는 루트 모션이 없어 그냥 두면 이동 키로 걸어 다닌다.
       이동 패킷의 입력 플래그로 서버에도 같은 이동부터 적용되므로 태그는 이 머신에만 붙인다 */
    if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
    {
        ASC->AddLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
        bAddedFlyImmobileTag = true;
    }

    /* 바라보는 방향은 이동 패킷에 실려 서버에도 전해진다 */
    if (AActor* Avatar = GetAvatarActorFromActorInfo())
    {
        Avatar->SetActorRotation(FRotator(0.f, FlyYaw, 0.f));
    }

    const float Delay = static_cast<float>(WireArriveTime - GetWorld()->GetTimeSeconds());
    if (Delay <= UE_KINDA_SMALL_NUMBER)
    {
        StartFly();
        return;
    }

    FlyDelayTask = UAbilityTask_WaitDelay::WaitDelay(this, Delay);
    FlyDelayTask->OnFinish.AddDynamic(this, &ThisClass::StartFly);
    FlyDelayTask->ReadyForActivation();
}

FROPWireFlyPayload UROPGA_PuppetString::MakeFlyMove(const FROPActionProperty_WireFly& WireFly) const
{
    FROPWireFlyPayload FlyMove;

    const ACharacter* Avatar = Cast<ACharacter>(GetAvatarActorFromActorInfo());
    const ACharacter* Target = Cast<ACharacter>(PendingWireHit.Target.Get());
    if (!Avatar)
    {
        return FlyMove;
    }

    FlyMove.Yaw = Avatar->GetActorRotation().Yaw;
    if (!Target)
    {
        return FlyMove;
    }

    const FVector ToTarget = Target->GetActorLocation() - Avatar->GetActorLocation();
    const float TouchDistance = Avatar->GetCapsuleComponent()->GetScaledCapsuleRadius() + Target->GetCapsuleComponent()->GetScaledCapsuleRadius();
    FlyMove.Yaw = ToTarget.Rotation().Yaw;
    FlyMove.Distance = FMath::Max(0.f, static_cast<float>(ToTarget.Size2D()) - TouchDistance - WireFly.StopGap);
    return FlyMove;
}

void UROPGA_PuppetString::StartFly()
{
    FlyDelayTask = nullptr;

    const FROPActionProperty_WireFly* WireFly = FindWireFly(GetCurrentActionName());
    if (!WireFly || !bHasFlyMove || FlyDistance <= 0.f)
    {
        return;
    }

    FlyTask = UROPAbilityTask_WireFly::CreateWireFlyTask(this, FlyYaw, FlyDistance, WireFly->Speed, WireFly->Gravity);
    FlyTask->ReadyForActivation();
}

void UROPGA_PuppetString::HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload)
{
    const FROPWireFlyPayload* FlyMove = EventTag == ROPGameplayTags::Event_Ability_LegionArm_WireFly ? Payload.GetPtr<FROPWireFlyPayload>() : nullptr;
    if (!FlyMove)
    {
        return;
    }

    FlyYaw = FlyMove->Yaw;
    FlyDistance = FlyMove->Distance;
    bHasFlyMove = true;
}

void UROPGA_PuppetString::OnServerFlyInputStarted()
{
    const FROPActionProperty_WireFly* WireFly = FindWireFly(GetCurrentActionName());
    const AActor* Avatar = GetAvatarActorFromActorInfo();
    if (!WireFly || !Avatar || FlyTask)
    {
        return;
    }

    /* 클라이언트가 고른 도착점이 서버가 아는 대상 앞에서 너무 멀면 받아들이지 않는다 */
    const FROPWireFlyPayload ServerMove = MakeFlyMove(*WireFly);
    const FVector ClientEnd = FRotator(0.f, FlyYaw, 0.f).Vector() * FlyDistance;
    const FVector ServerEnd = FRotator(0.f, ServerMove.Yaw, 0.f).Vector() * ServerMove.Distance;
    const float EndError = static_cast<float>(FVector::Dist2D(ClientEnd, ServerEnd));
    if (!bHasFlyMove || EndError > ServerFlyTolerance)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("Wire Fly rejected : %s end error %.0f cm (received %d)"), *GetNameSafe(Avatar), EndError, bHasFlyMove ? 1 : 0);
        CancelAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true);
        return;
    }

    StartFly();
}

void UROPGA_PuppetString::ClearFly()
{
    if (FlyDelayTask)
    {
        FlyDelayTask->EndTask();
        FlyDelayTask = nullptr;
    }
    if (FlyTask)
    {
        FlyTask->EndTask();
        FlyTask = nullptr;
    }

    if (ServerFlyInputHandle.IsValid())
    {
        if (UROPCharacterMovementComponent* Movement = GetROPMovement())
        {
            Movement->OnServerWireFlyInputStarted.Remove(ServerFlyInputHandle);
        }
        ServerFlyInputHandle.Reset();
    }

    if (bAddedFlyImmobileTag)
    {
        if (UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo())
        {
            ASC->RemoveLooseGameplayTag(ROPGameplayTags::State_Movement_Immobile);
        }
        bAddedFlyImmobileTag = false;
    }
}

UROPCharacterMovementComponent* UROPGA_PuppetString::GetROPMovement() const
{
    return CurrentActorInfo ? Cast<UROPCharacterMovementComponent>(CurrentActorInfo->MovementComponent.Get()) : nullptr;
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

    PendingWireHit = WireHit;
    WireArriveTime = GetWorld()->GetTimeSeconds() + Arm->GetFireDuration();
    bHasFlyMove = false;

    if (!HasAuthority(&CurrentActivationInfo))
    {
        return;
    }

    ConsumeLegionGauge();

    UE_LOG(LogROPAbility, Verbose, TEXT("Launch Wire : %s -> %s"), *GetNameSafe(GetAvatarActorFromActorInfo()), bHit ? *GetNameSafe(WireHit.Target.Get()) : TEXT("miss"));

    bWireHit = bHit;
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

    /* 날아가는 중이거나 피해로 죽었으면 끌어오지 않는다. 그동안 다른 사람이 먼저 끌고 갔으면 피해만 준다 */
    if (!FindWireFly(GetCurrentActionName()) && CanPullTarget(Target))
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
