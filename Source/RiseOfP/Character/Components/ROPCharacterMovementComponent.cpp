// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCharacterMovementComponent.h"
#include <GameFramework/Character.h>
#include <AbilitySystemInterface.h>
#include <AbilitySystemComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Net/UnrealNetwork.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

float UROPCharacterMovementComponent::GetMaxSpeed() const
{
    switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
		{
			/* 우선순위 : 행동 중 걷기 > 가드 > 질주 > 기본 */
			if (IsActionWalking())
			{
				return ActionMaxWalkSpeed;
			}

			if (IsGuarding())
			{
				return GuardMaxWalkSpeed;
			}

			if (IsSprinting())
			{
				return SprintMaxWalkSpeed;
			}

			/*if (bIsTargetFocus)
			{
				return TargetFocusMaxWalkSpeed;
			}*/

			return BaseMaxWalkSpeed;
		}
	}

	return Super::GetMaxSpeed();
}

void UROPCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);

	if (ROLE_Authority == GetOwnerRole())
	{
		OnPostUpdateMoveStateFlags();
	}
}

UROPCharacterMovementComponent::UROPCharacterMovementComponent()
{
    SetNetworkMoveDataContainer(CustomNetworkMoveDataContainer);
	SetIsReplicatedByDefault(true);
}

FNetworkPredictionData_Client* UROPCharacterMovementComponent::GetPredictionData_Client() const
{
    if (!ClientPredictionData)
    {
        UROPCharacterMovementComponent* MutableThis = const_cast<UROPCharacterMovementComponent*>(this);
        MutableThis->ClientPredictionData = new FROPNetworkPredictionData_Client_Character(*this);
    }

    return ClientPredictionData;
}

bool UROPCharacterMovementComponent::ClientUpdatePositionAfterServerUpdate()
{
    /* 이전 이동 입력/상태 플래그 저장 */
    const EROPMovementInputFlags InputFlagsBeforeReplay = MovementInputFlags;
    const EROPMovementStateFlags StateFlagsBeforeReplay = MovementStateFlags;

    const bool Result = Super::ClientUpdatePositionAfterServerUpdate();

    /* SavedMove실행 직후 이전 이동 입력/상태 플래그 복원 */
    MovementInputFlags = InputFlagsBeforeReplay;
    MovementStateFlags = StateFlagsBeforeReplay;

    return Result;
}

void UROPCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
    Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

    /* SimulatedProxy는 서버에서 복제된 상태 플래그를 그대로 쓴다 */
    if (CharacterOwner && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy)
    {
        MovementStateFlags = ResolveMovementStateFlags();
    }
}

void UROPCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UROPCharacterMovementComponent, MovementStateFlags, COND_SimulatedOnly);
}

void UROPCharacterMovementComponent::MoveAutonomous(float ClientTimeStamp, 
                                                    float DeltaTime, 
                                                    uint8 CompressedFlags, 
                                                    const FVector& NewAccel)
{
    if (const FROPCharacterNetworkMoveData* CurrentCustomNetworkMoveData = 
        static_cast<FROPCharacterNetworkMoveData*>(GetCurrentNetworkMoveData()))
    {
        /* 이동입력 플래그 갱신 */
        OnMoveAutonomous_MovementInputUpdate(*CurrentCustomNetworkMoveData);
    }

    Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

void UROPCharacterMovementComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UnbindAbilitySystem();

    Super::EndPlay(EndPlayReason);
}

void UROPCharacterMovementComponent::BindAbilitySystem(UAbilitySystemComponent* InAbilitySystemComponent)
{
    if (BoundAbilitySystemComponent.Get() == InAbilitySystemComponent && !MovementInputTagBindings.IsEmpty())
    {
        return;
    }

    UnbindAbilitySystem();

    if (nullptr == InAbilitySystemComponent)
    {
        return;
    }

    BoundAbilitySystemComponent = InAbilitySystemComponent;

    /* 감시할 태그와 그 태그가 켜고 끄는 입력 플래그. 새 이동 입력이 생기면 여기에 한 줄 추가한다. */
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Sprint_InputPress, EROPMovementInputFlags::Sprint });
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Guard_InputPress, EROPMovementInputFlags::Guard });
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Action, EROPMovementInputFlags::Action });
    MovementInputTagBindings.Add({ ROPGameplayTags::State_UseAbility, EROPMovementInputFlags::UseAbility });
    MovementInputTagBindings.Add({ ROPGameplayTags::State_TargetLock, EROPMovementInputFlags::Focus });

    for (FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        /* NewOrRemoved : 태그 개수가 0 -> 1 이상, 1 이상 -> 0 이 될 때만 호출된다. 하위 태그도 상위 태그 개수에 포함된다. */
        Binding.EventHandle = InAbilitySystemComponent
            ->RegisterGameplayTagEvent(Binding.Tag, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &ThisClass::OnMovementInputTagChanged);

        /* 이벤트는 변화가 있을 때만 오므로, 연결 시점의 상태를 한 번 반영한다 */
        SetMovementInputFlag(Binding.InputFlag, InAbilitySystemComponent->HasMatchingGameplayTag(Binding.Tag));
    }
}

void UROPCharacterMovementComponent::UnbindAbilitySystem()
{
    /* ASC와 끊어지기 전에 수행 중인 이동 상태를 정리한다.
       질주 이동 중이었다면 여기서 종료 이벤트가 나가 Stamina 소모 어빌리티가 끝난다. */
    if (ROLE_Authority == GetOwnerRole())
    {
        SetActiveMovementStateFlags(EROPMovementStateFlags::None);
    }

    UAbilitySystemComponent* ASC = BoundAbilitySystemComponent.Get();

    for (const FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        if (ASC && Binding.EventHandle.IsValid())
        {
            ASC->RegisterGameplayTagEvent(Binding.Tag, EGameplayTagEventType::NewOrRemoved).Remove(Binding.EventHandle);
        }

        SetMovementInputFlag(Binding.InputFlag, false);
    }

    MovementInputTagBindings.Reset();
    BoundAbilitySystemComponent.Reset();
}

bool UROPCharacterMovementComponent::IsSprinting() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Sprint);
}

bool UROPCharacterMovementComponent::IsActionWalking() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Action);
}

bool UROPCharacterMovementComponent::IsGuarding() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Guard);
}

bool UROPCharacterMovementComponent::IsUsingAbility() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::UseAbility);
}

void UROPCharacterMovementComponent::OnMoveAutonomous_MovementInputUpdate(const FROPCharacterNetworkMoveData& InNetworkMoveData)
{
    MovementInputFlags = InNetworkMoveData.MovementInputFlags;
}

void UROPCharacterMovementComponent::OnPostUpdateMoveStateFlags()
{
	EROPMovementStateFlags NewActiveFlags = EROPMovementStateFlags::None;

	const bool bMoving =
		IsMovingOnGround() &&
		!GetCurrentAcceleration().IsNearlyZero() &&
		Velocity.SizeSquared2D() > FMath::Square(MinSprintDrainSpeed);

	if (IsSprinting() && bMoving)
	{
		NewActiveFlags |= EROPMovementStateFlags::Sprint;
	}

	/* 가드는 멈춰 있어도 가드이므로 상태 플래그를 그대로 따른다.
	   (가드 입력은 눌려 있지만 행동 중이라 상태 플래그가 꺼진 동안은 포함되지 않는다) */
	if (IsGuarding())
	{
		NewActiveFlags |= EROPMovementStateFlags::Guard;
	}

	SetActiveMovementStateFlags(NewActiveFlags);
}

void UROPCharacterMovementComponent::SetActiveMovementStateFlags(EROPMovementStateFlags NewActiveFlags)
{
    if (NewActiveFlags == ActiveMovementStateFlags)
    {
        return;
    }

    const EROPMovementStateFlags OldActiveFlags = ActiveMovementStateFlags;
    ActiveMovementStateFlags = NewActiveFlags;
    OnActiveMovementStateChanged.Broadcast(OldActiveFlags, NewActiveFlags);

    /* 상태별 시작/종료를 GameplayEvent로 알린다. 서버 전용 어빌리티가 이 이벤트로 발동/종료한다.
       클라이언트의 어빌리티 실행 여부와 무관하게, 서버가 확인한 실제 상태만 기준으로 한다.
        - Sprint : UROPGA_SprintDrain (Stamina 소모)
        - Guard  : UROPGA_Guarding    (State.Guard.Guarding 부여) */
    IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(CharacterOwner);
    UAbilitySystemComponent* ASC = AbilitySystemInterface ? AbilitySystemInterface->GetAbilitySystemComponent() : nullptr;
    if (nullptr == ASC)
    {
        return;
    }

    auto SendStateEvent = [this, ASC, OldActiveFlags, NewActiveFlags](EROPMovementStateFlags Flag, const FGameplayTag& StartTag, const FGameplayTag& EndTag)
    {
        const bool bWasStateActive = EnumHasAnyFlags(OldActiveFlags, Flag);
        const bool bIsStateActive = EnumHasAnyFlags(NewActiveFlags, Flag);
        if (bWasStateActive == bIsStateActive)
        {
            return;
        }

        const FGameplayTag EventTag = bIsStateActive ? StartTag : EndTag;

        FGameplayEventData Payload;
        Payload.EventTag = EventTag;
        Payload.Instigator = CharacterOwner;
        Payload.Target = CharacterOwner;

        ASC->HandleGameplayEvent(EventTag, &Payload);
    };

    SendStateEvent(EROPMovementStateFlags::Sprint,
        ROPGameplayTags::Event_Character_Movement_SprintStart,
        ROPGameplayTags::Event_Character_Movement_SprintEnd);

    SendStateEvent(EROPMovementStateFlags::Guard,
        ROPGameplayTags::Event_Character_Movement_GuardStart,
        ROPGameplayTags::Event_Character_Movement_GuardEnd);
}

EROPMovementStateFlags UROPCharacterMovementComponent::ResolveMovementStateFlags() const
{
    EROPMovementStateFlags NewStateFlags = EROPMovementStateFlags::None;

    /* Action : 조작 중인 클라이언트가 보낸 입력 플래그를 따른다.
       서버는 자신의 ASC 태그로도 검사해서, 클라이언트가 플래그를 빼고 보내도 느린 속도로 계산한다.
       (AI가 조작하는 몬스터는 입력 플래그가 없으므로 이 서버 검사만으로 적용된다) */
    const bool bActionInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Action);
    const bool bIsAuthority = (ROLE_Authority == GetOwnerRole());
    const bool bActionForcedByServer = bIsAuthority && HasOwnerGameplayTag(ROPGameplayTags::State_Action);
    const bool bAction = bActionInput || bActionForcedByServer;
    if (bAction)
    {
        NewStateFlags |= EROPMovementStateFlags::Action;
    }

    /* UseAbility : Action과 같은 방식. 전신 어빌리티(공격 등) 실행 중.
       속도 제한은 없지만 아래에서 가드·질주 상태를 끈다. */
    const bool bUseAbilityInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::UseAbility);
    const bool bUseAbilityForcedByServer = bIsAuthority && HasOwnerGameplayTag(ROPGameplayTags::State_UseAbility);
    const bool bUseAbility = bUseAbilityInput || bUseAbilityForcedByServer;
    if (bUseAbility)
    {
        NewStateFlags |= EROPMovementStateFlags::UseAbility;
    }

    /* Guard : Action과 같은 방식. 입력 플래그를 따르되 서버는 자신의 태그로도 검사한다.
       행동 중이거나 전신 어빌리티 실행 중에는 가드 이동 상태가 되지 않는다. */
    const bool bGuardInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Guard);
    const bool bGuardForcedByServer = bIsAuthority && HasOwnerGameplayTag(ROPGameplayTags::State_Guard_InputPress);
    const bool bGuard = (bGuardInput || bGuardForcedByServer) && !bAction && !bUseAbility;
    if (bGuard)
    {
        NewStateFlags |= EROPMovementStateFlags::Guard;
    }

    /* Sprint : 입력이 켜져 있고, 행동/전신 어빌리티/가드 중이 아니고, 질주 차단 태그가 없을 때만 실제 질주 상태가 된다.
       행동/전신 어빌리티/가드 중에는 질주 상태 자체가 꺼지므로 스태미나 소모 등 질주에 딸린 처리도 함께 멈춘다.
       질주 어빌리티는 끝나지 않으므로, 질주 키를 누른 채 가드를 풀면 바로 질주로 돌아간다. */
    const bool bSprint = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Sprint) && !bAction && !bUseAbility && !bGuard && !IsSprintBlocked();
    if (bSprint)
    {
        NewStateFlags |= EROPMovementStateFlags::Sprint;
    }

    /* Focus(타겟잠금) : 입력 플래그가 켜져 있고, 이 머신의 타겟잠금 컴포넌트에 대상이 있을 때만.
       (조작 중인 머신 = 자기가 고른 대상, 서버 = 검증해 받은 대상) 질주 중에는 이동 방향으로 달린다. */
    FVector TargetLockLocation;
    if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Focus) && !bSprint && GetTargetLockLocation(TargetLockLocation))
    {
        NewStateFlags |= EROPMovementStateFlags::Focus;
    }

    return NewStateFlags;
}

bool UROPCharacterMovementComponent::HasOwnerGameplayTag(const FGameplayTag& Tag) const
{
    const IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(CharacterOwner);
    const UAbilitySystemComponent* ASC = AbilitySystemInterface ? AbilitySystemInterface->GetAbilitySystemComponent() : nullptr;

    return ASC && ASC->HasMatchingGameplayTag(Tag);
}

bool UROPCharacterMovementComponent::GetTargetLockLocation(FVector& OutLocation) const
{
    if (!bSearchedTargetLockComponent && CharacterOwner)
    {
        CachedTargetLockComponent = UROPGameplayFunctionLibrary::GetTargetLockComponent(CharacterOwner);
        bSearchedTargetLockComponent = true;
    }

    const UROPTargetLockComponent* TargetLockComponent = CachedTargetLockComponent.Get();
    return TargetLockComponent && TargetLockComponent->GetLockedTargetLocation(OutLocation);
}

FRotator UROPCharacterMovementComponent::ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const
{
    if (EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Focus) && UpdatedComponent)
    {
        FVector TargetLocation;
        if (GetTargetLockLocation(TargetLocation))
        {
            const FVector ToTarget = (TargetLocation - UpdatedComponent->GetComponentLocation()).GetSafeNormal2D();
            if (!ToTarget.IsNearlyZero())
            {
                /* 목표 회전만 돌려준다. 엔진(PhysicsRotation)이 RotationRate만큼씩 돌린다 */
                return FRotator(0.f, ToTarget.Rotation().Yaw, 0.f);
            }
        }
    }

    return Super::ComputeOrientToMovementRotation(CurrentRotation, DeltaTime, DeltaRotation);
}

void UROPCharacterMovementComponent::OnMovementInputTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    /* Tag는 등록한 태그 그대로 온다. (하위 태그가 붙어도 등록한 상위 태그로 호출된다) */
    for (const FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        if (Binding.Tag == Tag)
        {
            SetMovementInputFlag(Binding.InputFlag, NewCount > 0);
            return;
        }
    }
}

void UROPCharacterMovementComponent::SetMovementInputFlag(EROPMovementInputFlags InputFlag, bool bEnable)
{
    /* 조작 중인 머신에서는 이 값이 SavedMove와 이동 패킷에 실려 서버로 간다.
       서버의 원격 플레이어 캐릭터에서는 MoveAutonomous가 패킷 값으로 덮어쓰므로 여기서 넣은 값은 쓰이지 않는다. */
    if (bEnable)
    {
        MovementInputFlags |= InputFlag;
    }
    else
    {
        MovementInputFlags &= ~InputFlag;
    }
}

bool UROPCharacterMovementComponent::IsSprintBlocked() const
{
    const IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(CharacterOwner);
    const UAbilitySystemComponent* ASC = AbilitySystemInterface ? AbilitySystemInterface->GetAbilitySystemComponent() : nullptr;

    /* 부모 태그로 검사하므로 State.Sprint.Block.Exhausted 등 하위 태그가 하나라도 있으면 차단 */
    return ASC && ASC->HasMatchingGameplayTag(ROPGameplayTags::State_Sprint_Block);
}
