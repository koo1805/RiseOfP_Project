// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCharacterMovementComponent.h"
#include <AIController.h>
#include <Navigation/PathFollowingComponent.h>
#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimMontage.h>
#include <Animation/AnimNotifyState/ROPAnimNotifyState_RootMotionScale.h>
#include <AbilitySystemInterface.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Net/UnrealNetwork.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

/* 1 = 서버가 원격 플레이어의 캐릭터 방향을 클라이언트가 보낸 값으로 맞춘다 (OnMoveAutonomous_FacingUpdate). 0 = 끔 (비교 시험용) */
static TAutoConsoleVariable<int32> CVarROPNetClientFacing(
    TEXT("ROP.Net.ClientFacing"), 1,
    TEXT("1 = server uses the client's facing (yaw) sent with each move for remote players, 0 = server computes facing itself"));

/* 틈에 끼였을 때 스스로 빠져나오기 (UpdateUnstuck) : 0 = 끔, 1 = 켬 */
static TAutoConsoleVariable<int32> CVarROPUnstuck(
    TEXT("ROP.Unstuck"), 1,
    TEXT("0 = off, 1 = the player steps out by itself when stuck in a gap between rocks"));

/* 1 = 낙하 추적 로그 (FallStart / Landed / 이벤트 없이 끝난 짧은 낙하) */
static TAutoConsoleVariable<int32> CVarROPDebugFalling(
    TEXT("ROP.Debug.Falling"), 0,
    TEXT("1 = log fall tracking of the character movement component (FallStart / Landed with height / short falls without events)"));

float UROPCharacterMovementComponent::GetMaxSpeed() const
{
    /* 행동 불능(기절·사망) : 걸어서 움직이지 않는다 (몽타주 루트 모션은 별도로 적용된다) */
    if (IsIncapacitated() || IsImmobile())
    {
        return 0.f;
    }

    switch (MovementMode)
	{
	case MOVE_Walking:
	case MOVE_NavWalking:
		{
			/* 우선순위 : 네비 이동 > 행동 중 걷기 > 가드 > 질주 > 기본 */
            if (bIsUsingAINavi && MaxAINaviMoveSpeed > 0.f)
            {
                return MaxAINaviMoveSpeed;
            }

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

FRotator UROPCharacterMovementComponent::GetDeltaRotation(float DeltaTime) const
{
    /* AI 내비 이동 중(몽타주 UseNavi 구간)이면 그 회전 속도로 돈다 (Yaw만) */
    if (bIsUsingAINavi && AINaviTurnSpeed > 0.f)
    {
        return FRotator(0.f, AINaviTurnSpeed * DeltaTime, 0.f);
    }

    /* 타겟잠금 중에는 대상 쪽으로 보간하듯 돈다 : 남은 각도에 비례한 속도라 처음엔 빠르고 다가갈수록 느려진다.
       (일정한 속도로 돌면 대상을 바꿀 때 뚝 멈춰 휙 도는 것처럼 보인다) */
    FVector TargetLocation;
    if (FocusRotationInterpSpeed > 0.f && UpdatedComponent
        && EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Focus) && GetTargetLockLocation(TargetLocation))
    {
        const FVector ToTarget = (TargetLocation - UpdatedComponent->GetComponentLocation()).GetSafeNormal2D();
        if (!ToTarget.IsNearlyZero())
        {
            const float RemainingYaw = FMath::Abs(FMath::FindDeltaAngleDegrees(UpdatedComponent->GetComponentRotation().Yaw, ToTarget.Rotation().Yaw));

            /* 너무 느려져 끝까지 못 도는 일이 없게 최소 속도를 두고, 원래 회전 속도보다 빨라지지는 않게 한다 */
            const float YawRate = FMath::Clamp(RemainingYaw * FocusRotationInterpSpeed, FocusRotationMinRateYaw, FMath::Max(FocusRotationMinRateYaw, RotationRate.Yaw));
            return FRotator(0.f, YawRate * DeltaTime, 0.f);
        }
    }

    return Super::GetDeltaRotation(DeltaTime);
}

void UROPCharacterMovementComponent::OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity)
{
	Super::OnMovementUpdated(DeltaSeconds, OldLocation, OldVelocity);

	if (ROLE_Authority == GetOwnerRole())
	{
		OnPostUpdateMoveStateFlags();
		UpdateSafeGroundTracking();
	}

    /* 질주 공격 판정용 기록. 조작 중인 클라이언트와 서버만 (다른 클라이언트의 화면은 이동을 계산하지 않는다) */
    if (CharacterOwner && !CharacterOwner->bClientUpdating && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy)
    {
        RecordSprintMove();
        UpdateUnstuck(DeltaSeconds);
        UpdateFallTracking(OldLocation);
    }

    /* 임시 측정용 (2026-12-15, ROP.Debug.ComboNet 2) : 루트 모션 몽타주 재생 중 이동 하나마다
       몽타주 위치 / 재생 속도 / 루트 모션 배율 / 위치를 찍는다. 서버와 클라이언트 로그를 MT(이동 시각)로 나란히 놓고 비교한다.
       보정 후 재실행(bClientUpdating)과 다른 클라이언트의 화면(SimulatedProxy)은 찍지 않는다 */
    if (CharacterOwner && !CharacterOwner->bClientUpdating && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy && CharacterOwner->IsPlayerControlled())
    {
        static const IConsoleVariable* ComboNetCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.ComboNet"));
        const FAnimMontageInstance* TraceMontageInstance = (ComboNetCVar && ComboNetCVar->GetInt() >= 2) ? CharacterOwner->GetRootMotionAnimMontageInstance() : nullptr;
        if (TraceMontageInstance && UpdatedComponent)
        {
            const FVector TraceLocation = UpdatedComponent->GetComponentLocation();
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | MoveTrace dt=%.4f rate=%.3f scale=%.3f loc=(%.1f, %.1f) yaw=%.1f"),
                *ROPComboNetDebug::Describe(CharacterOwner), DeltaSeconds, TraceMontageInstance->GetPlayRate(),
                CharacterOwner->GetAnimRootMotionTranslationScale(), TraceLocation.X, TraceLocation.Y, UpdatedComponent->GetComponentRotation().Yaw);
        }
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

    /* 밀림도 저장 : 재실행하는 이동마다 그 이동의 값으로 바뀐다 (FROPSavedMove_Character::PrepMoveFor) */
    const FVector KnockbackVelocityBeforeReplay = HitReactKnockbackVelocity;
    const float KnockbackTimeBeforeReplay = HitReactKnockbackTimeRemaining;

    /* 임시 측정용 (ROP.Debug.ComboNet) : 재실행 전후의 위치 / 방향 */
    const FNetworkPredictionData_Client_Character* DebugClientData = HasPredictionData_Client() ? GetPredictionData_Client_Character() : nullptr;
    const bool bDebugReplay = DebugClientData && DebugClientData->bUpdatePosition && UpdatedComponent && ROPComboNetDebug::IsEnabled();
    const FVector DebugLocBefore = bDebugReplay ? UpdatedComponent->GetComponentLocation() : FVector::ZeroVector;
    const float DebugYawBefore = bDebugReplay ? UpdatedComponent->GetComponentRotation().Yaw : 0.f;
    const int32 DebugNumMoves = bDebugReplay ? DebugClientData->SavedMoves.Num() : 0;
    const float DebugFirstTime = (bDebugReplay && DebugNumMoves > 0) ? DebugClientData->SavedMoves[0]->TimeStamp : -1.f;

    const bool Result = Super::ClientUpdatePositionAfterServerUpdate();

    if (bDebugReplay)
    {
        const FVector LocAfter = UpdatedComponent->GetComponentLocation();
        UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | Replay moves=%d from=%.3f start=(%.0f,%.0f) yaw=%.1f -> end=(%.0f,%.0f) yaw=%.1f moved=%.1f"),
            *ROPComboNetDebug::Describe(CharacterOwner), DebugNumMoves, DebugFirstTime, DebugLocBefore.X, DebugLocBefore.Y, DebugYawBefore,
            LocAfter.X, LocAfter.Y, UpdatedComponent->GetComponentRotation().Yaw, FVector::Dist2D(DebugLocBefore, LocAfter));
    }

    /* SavedMove실행 직후 이전 이동 입력/상태 플래그 복원 */
    MovementInputFlags = InputFlagsBeforeReplay;
    MovementStateFlags = StateFlagsBeforeReplay;
    HitReactKnockbackVelocity = KnockbackVelocityBeforeReplay;
    HitReactKnockbackTimeRemaining = KnockbackTimeBeforeReplay;

    return Result;
}

void UROPCharacterMovementComponent::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
    Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

    /* SimulatedProxy는 서버에서 복제된 상태 플래그를 그대로 쓴다 */
    if (CharacterOwner && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy)
    {
        MovementStateFlags = ResolveMovementStateFlags();

        UpdateWireSmashMode(DeltaSeconds);

        if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Unstuck))
        {
            ExecuteUnstuck();
        }

        /* 이어서 엔진이 이번 이동의 루트 모션을 뽑는다. 그 전에 배율을 정해 둔다 */
        UpdateAnimRootMotionTranslationScale();

        ApplyPlayerKnockback(DeltaSeconds);
    }
}

void UROPCharacterMovementComponent::UpdateAnimRootMotionTranslationScale()
{
    if (!CharacterOwner)
    {
        return;
    }

    float NewScale = 1.f;

    /* 제자리 기절 (State.Downed.InPlace, 낙사) : 쓰러짐 몽타주의 루트 이동을 쓰지 않는다.
       안전 지점으로 되돌려진 자리가 좁은 길이면 쓰러지는 동작의 이동(1.3 ~ 1.7 m)에 밀려 다시 떨어진다
       (2026-12-20 시험 : 폭 2 m 계단으로 되돌아간 뒤 기절한 채 12 m 낙하).
       태그는 기절 Ability가 서버와 조작 중인 클라이언트에서 각각 붙인다 */
    if (HasOwnerGameplayTag(ROPGameplayTags::State_Downed_InPlace))
    {
        if (!FMath::IsNearlyZero(CharacterOwner->GetAnimRootMotionTranslationScale()))
        {
            CharacterOwner->SetAnimRootMotionTranslationScale(0.f);
        }
        return;
    }

    /* 지금 루트 모션을 내는 몽타주의 재생 위치가 배율 구간 안인지 본다.
       (끊겨서 블렌드 아웃 중인 이전 몽타주는 루트 모션을 내지 않으므로 여기에 잡히지 않는다) */
    if (const FAnimMontageInstance* MontageInstance = CharacterOwner->GetRootMotionAnimMontageInstance())
    {
        if (const UAnimMontage* Montage = MontageInstance->Montage)
        {
            const float Position = MontageInstance->GetPosition();

            for (const FAnimNotifyEvent& NotifyEvent : Montage->Notifies)
            {
                const UROPAnimNotifyState_RootMotionScale* ScaleNotify = Cast<UROPAnimNotifyState_RootMotionScale>(NotifyEvent.NotifyStateClass);
                /* 시작 쪽에 조금 여유를 둔다. 0초부터 놓은 구간의 실제 시작 시각이 0보다 조금 크게 저장되어 있어서(0.0001초),
                   여유가 없으면 몽타주 위치가 0인 첫 이동에는 배율이 걸리지 않는다 */
                if (ScaleNotify && Position >= NotifyEvent.GetTriggerTime() - 0.001f && Position <= NotifyEvent.GetEndTriggerTime())
                {
                    NewScale = ScaleNotify->GetTranslationScale();
                    break;
                }
            }

            /* 피격 몽타주 : 히트 데이터의 KnockbackScale */
            if (HitReactScaleMontage.IsValid() && Montage == HitReactScaleMontage.Get())
            {
                NewScale *= HitReactRootMotionScale;

                /* 서버의 원격 플레이어 : 몽타주는 서버가 먼저 시작하지만, 이동은 클라이언트가 피격을 시작한 이동부터 한다.
                   먼저 움직이면 지연만큼 앞서 나가 위치가 크게 벌어진다 (2026-12-31 지연 200ms : 식인곰 Skill_03 420cm) */
                if (IsServerRemotePlayer() && !EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Reaction))
                {
                    NewScale = 0.f;
                }
            }
        }
    }

    if (!FMath::IsNearlyEqual(CharacterOwner->GetAnimRootMotionTranslationScale(), NewScale))
    {
        CharacterOwner->SetAnimRootMotionTranslationScale(NewScale);
    }
}

void UROPCharacterMovementComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION(UROPCharacterMovementComponent, MovementStateFlags, COND_SimulatedOnly);
	DOREPLIFETIME_CONDITION(UROPCharacterMovementComponent, WireFlyEndLocation, COND_SimulatedOnly);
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

        /* 캐릭터 방향을 클라이언트의 이동 시작 방향으로 (서버가 원격 플레이어의 이동을 처리할 때만) */
        OnMoveAutonomous_FacingUpdate(*CurrentCustomNetworkMoveData);

        /* 이동 입력으로 동작을 끝낸 이동이면 서버도 이 이동을 처리하기 전에 끝낸다 */
        OnMoveAutonomous_MoveCancel(NewAccel);
    }

    /* 서버 : 지금 처리하는 이동의 클라이언트 시각. 이 이동을 처리하는 동안 실행되는 몽타주 노티파이가 읽는다.
       (클라이언트의 보정 후 재실행도 이 함수를 거치므로 서버일 때만 저장한다) */
    if (CharacterOwner && CharacterOwner->HasAuthority())
    {
        ServerClientMoveTimeStamp = ClientTimeStamp;
        bHasServerClientMoveTimeStamp = true;
    }

    Super::MoveAutonomous(ClientTimeStamp, DeltaTime, CompressedFlags, NewAccel);
}

void UROPCharacterMovementComponent::OnClientTimeStampResetDetected()
{
    Super::OnClientTimeStampResetDetected();

    /* 엔진은 이 함수를 부른 직후 서버 기준값(CurrentClientTimeStamp)에서 MinTimeBetweenTimeStampResets를 뺀다.
       이어서 처리되는 이동(MoveAutonomous)은 되돌려진 시각으로 온다. 저장해 둔 시각과 기록을 같은 양만큼 옮겨 둔다 */
    if (bHasServerClientMoveTimeStamp)
    {
        ServerClientMoveTimeStamp -= MinTimeBetweenTimeStampResets;
    }

    OnServerClientMoveTimeStampReset.Broadcast(MinTimeBetweenTimeStampResets);
}

bool UROPCharacterMovementComponent::GetServerClientMoveTimeStamp(float& OutTimeStamp) const
{
    if (!bHasServerClientMoveTimeStamp)
    {
        return false;
    }

    OutTimeStamp = ServerClientMoveTimeStamp;
    return true;
}

void UROPCharacterMovementComponent::ClientAdjustRootMotionPosition_Implementation(float TimeStamp, float ServerMontageTrackPosition, FVector ServerLoc, FVector_NetQuantizeNormal ServerRotation, float ServerVelZ, FMovementBaseInterfaceData* ServerMovementBaseInterfaceData, FName ServerBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode)
{
    if (!HasValidData() || !IsActive())
    {
        return;
    }

    /* 엔진 처리에서 "몽타주 위치를 서버 값으로 맞추고 루트 모션을 다시 계산"하는 부분만 뺀 것 (위치 + 회전 보정).
       재실행은 저장된 이동에 들어 있는 루트 모션(그 이동 때 클라이언트가 뽑아 둔 값)으로 한다. 이유는 헤더 설명 참고 */
    ClientAdjustPosition_Implementation(TimeStamp, ServerLoc, ServerVelZ * -GetGravityDirection(), ServerMovementBaseInterfaceData, ServerBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode);

    FNetworkPredictionData_Client_Character* ClientData = GetPredictionData_Client_Character();
    check(ClientData);

    /* 받아들여지지 않은(이미 지난) 보정이면 여기서 끝 */
    if (!ClientData->LastAckedMove.IsValid() || ClientData->LastAckedMove->TimeStamp != TimeStamp)
    {
        return;
    }

    /* 루트 모션 재실행은 폰의 회전을 기준으로 하므로 회전도 서버 값으로 맞춘다 (엔진과 같음) */
    const FRotator DecompressedRot(ServerRotation.X * 180.f, ServerRotation.Y * 180.f, ServerRotation.Z * 180.f);
    CharacterOwner->SetActorRotation(DecompressedRot);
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
    /* 반응 중 (낙하·착지 등) : 가드·질주 상태를 끈다 (속도 제한은 없다) */
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Reaction, EROPMovementInputFlags::Reaction });
    MovementInputTagBindings.Add({ ROPGameplayTags::State_TargetLock, EROPMovementInputFlags::Focus });
    /* 행동 불능 : 두 태그가 같은 플래그를 켠다 (OnMovementInputTagChanged가 둘 중 하나라도 있으면 켜 둔다) */
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Downed, EROPMovementInputFlags::Incapacitated });
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Dead, EROPMovementInputFlags::Incapacitated });
    /* 이동 정지 (상호작용 어빌리티 등이 붙인다) */
    MovementInputTagBindings.Add({ ROPGameplayTags::State_Movement_Immobile, EROPMovementInputFlags::Immobile });

    for (FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        /* NewOrRemoved : 태그 개수가 0 -> 1 이상, 1 이상 -> 0 이 될 때만 호출된다. 하위 태그도 상위 태그 개수에 포함된다. */
        Binding.EventHandle = InAbilitySystemComponent
            ->RegisterGameplayTagEvent(Binding.Tag, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &ThisClass::OnMovementInputTagChanged);
    }

    /* 이벤트는 변화가 있을 때만 오므로, 연결 시점의 상태를 한 번 반영한다
       (같은 플래그를 켜는 태그가 여럿일 수 있으므로 등록을 마친 뒤 플래그별로 계산한다) */
    for (const FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        SetMovementInputFlag(Binding.InputFlag, HasAnyTagForInputFlag(Binding.InputFlag));
    }
}

bool UROPCharacterMovementComponent::HasAnyTagForInputFlag(EROPMovementInputFlags InputFlag) const
{
    const UAbilitySystemComponent* ASC = BoundAbilitySystemComponent.Get();
    if (!ASC)
    {
        return false;
    }

    for (const FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        if (Binding.InputFlag == InputFlag && ASC->HasMatchingGameplayTag(Binding.Tag))
        {
            return true;
        }
    }

    return false;
}

void UROPCharacterMovementComponent::StartAINavi(const FROPAINaviRequest& Request)
{
    const bool bLog = UROPMonsterSkillComponent::IsDebugLogEnabled();
    AActor* GoalActor = Request.GoalActor.Get();
    AActor* FocusActor = Request.FocusActor.Get();
    if (!CharacterOwner || !CharacterOwner->HasAuthority() || bIsUsingAINavi)
    {
        if (bLog && CharacterOwner && CharacterOwner->HasAuthority())
        {
            UE_LOG(LogROPCharacter, Warning, TEXT("[AINavi] [%s] start SKIPPED : already using"), *GetNameSafe(CharacterOwner));
        }
        return;
    }

    AAIController* AIController = Cast<AAIController>(CharacterOwner->GetController());
    if (!AIController)
    {
        if (bLog)
        {
            UE_LOG(LogROPCharacter, Warning, TEXT("[AINavi] [%s] start SKIPPED : no AI controller"), *GetNameSafe(CharacterOwner));
        }
        return;
    }

    /* 속도는 GetMaxSpeed, 회전 속도는 GetDeltaRotation이 이 값을 본다 (RotationRate는 건드리지 않는다) */
    bIsUsingAINavi = true;
    MaxAINaviMoveSpeed = Request.MoveSpeed;
    AINaviTurnSpeed = Request.TurnSpeed;

    /* 몬스터는 컨트롤러 방향으로 회전한다 (bUseControllerDesiredRotation).
       바라볼 액터가 있으면 포커스, 없으면 길찾기가 이동 방향을 포커스로 잡게 한다 (bCanStrafe = false) */
    if (FocusActor)
    {
        AIController->SetFocus(FocusActor);
    }
    const bool bCanStrafe = FocusActor != nullptr;

    /* 몽타주 루트 모션이 켜져 있으면 이 이동은 무시된다 -> 같은 구간에 DisableRootMotion 노티파이가 있어야 한다 */
    const TCHAR* MoveResult = TEXT("no move (turn only)");
    if (Request.MoveSpeed > 0.f)
    {
        const EPathFollowingRequestResult::Type Result = GoalActor
            ? AIController->MoveToActor(GoalActor, Request.AcceptanceRadius, true, true, bCanStrafe)
            : AIController->MoveToLocation(Request.GoalLocation, Request.AcceptanceRadius, true, true, false, bCanStrafe);

        switch (Result)
        {
        case EPathFollowingRequestResult::RequestSuccessful: 
            MoveResult = TEXT("move requested"); 
            break;

        case EPathFollowingRequestResult::AlreadyAtGoal:     
            MoveResult = TEXT("already at goal"); 
            break;

        default:                                             
            MoveResult = TEXT("move FAILED (no path?)"); 
            break;
        }
    }

    if (bLog)
    {
        const FVector Goal = GoalActor ? GoalActor->GetActorLocation() : Request.GoalLocation;
        UE_LOG(LogROPCharacter, Log, TEXT("[AINavi] [%s] START -> %s : dist %.0f, move %.0f, turn %.0f, radius %.0f, face %s, root motion %s : %s"),
            *GetNameSafe(CharacterOwner), GoalActor ? *GetNameSafe(GoalActor) : *Request.GoalLocation.ToCompactString(),
            FVector::Dist2D(CharacterOwner->GetActorLocation(), Goal),
            Request.MoveSpeed, Request.TurnSpeed, Request.AcceptanceRadius, FocusActor ? *GetNameSafe(FocusActor) : TEXT("move direction"),
            CharacterOwner->IsPlayingRootMotion() ? TEXT("ON (move ignored!)") : TEXT("off"), MoveResult);
    }
}

void UROPCharacterMovementComponent::EndAINavi()
{
    if (!bIsUsingAINavi)
    {
        return;
    }

    if (CharacterOwner)
    {
        AAIController* AIController = Cast<AAIController>(CharacterOwner->GetController());
        if (AIController)
        {
            if (UROPMonsterSkillComponent::IsDebugLogEnabled())
            {
                /* 거리 기준 : 길찾기 목표 액터 → 바라보던 액터 → 길찾기 목표 지점 순 (멈추기 전에 읽는다) */
                const UPathFollowingComponent* PathComp = AIController->GetPathFollowingComponent();
                const AActor* GoalActor = PathComp ? PathComp->GetMoveGoal() : nullptr;
                if (!GoalActor)
                {
                    GoalActor = AIController->GetFocusActor();
                }
                const bool bHasGoalLocation = !GoalActor && PathComp && PathComp->GetStatus() != EPathFollowingStatus::Idle;
                const FVector Goal = GoalActor ? GoalActor->GetActorLocation()
                    : (bHasGoalLocation ? PathComp->GetPathDestination() : FVector::ZeroVector);
                UE_LOG(LogROPCharacter, Log, TEXT("[AINavi] [%s] END : dist to %s %.0f, speed %.0f"),
                    *GetNameSafe(CharacterOwner), GoalActor ? *GetNameSafe(GoalActor) : (bHasGoalLocation ? TEXT("goal point") : TEXT("(none)")),
                    (GoalActor || bHasGoalLocation) ? FVector::Dist2D(CharacterOwner->GetActorLocation(), Goal) : -1.f,
                    Velocity.Size2D());
            }

            /* 이동 요청은 저절로 취소되지 않는다 -> 다음 동작 중에 계속 달리지 않도록 멈춘다 */
            AIController->StopMovement();
            AIController->ClearFocus(EAIFocusPriority::Gameplay);
        }
    }

    bIsUsingAINavi = false;
    MaxAINaviMoveSpeed = 0.f;
    AINaviTurnSpeed = 0.f;
}

void UROPCharacterMovementComponent::UnbindAbilitySystem()
{
    /* ASC와 끊어지기 전에 수행 중인 이동 상태를 정리한다.
       질주 이동 중이었다면 여기서 종료 이벤트가 나가 Stamina 소모 어빌리티가 끝난다. */
    if (ROLE_Authority == GetOwnerRole())
    {
        SetActiveMovementStateFlags(EROPMovementStateFlags::None);
    }

    PendingMoveCancelExpireTime = -1.0;
    MoveCancelLeniencyEndTime = -1.0;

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

bool UROPCharacterMovementComponent::WasSprintMovingWithin(float WithinSeconds) const
{
    const UWorld* World = GetWorld();
    if (!World || LastSprintMoveTime < 0.0)
    {
        return false;
    }

    return World->GetTimeSeconds() - LastSprintMoveTime <= FMath::Max(0.f, WithinSeconds);
}

bool UROPCharacterMovementComponent::IsSprintMoving() const
{
    return IsSprinting() &&
        IsMovingOnGround() &&
        !GetCurrentAcceleration().IsNearlyZero() &&
        Velocity.SizeSquared2D() > FMath::Square(MinSprintDrainSpeed);
}

void UROPCharacterMovementComponent::RecordSprintMove()
{
    const UWorld* World = GetWorld();
    if (!World)
    {
        return;
    }

    const bool bSprintMoving = IsSprintMoving();
    if (bSprintMoving)
    {
        LastSprintMoveTime = World->GetTimeSeconds();
    }

    /* 확인용 (ROP.Debug.ComboNet) : 질주 이동이 시작 / 끝날 때만 찍는다 */
    if (bSprintMoving != bWasSprintMoving && ROPComboNetDebug::IsEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | SprintMove %s t=%.3f"),
            *ROPComboNetDebug::Describe(CharacterOwner), bSprintMoving ? TEXT("START") : TEXT("END"), World->GetTimeSeconds());
    }

    bWasSprintMoving = bSprintMoving;
}

FVector UROPCharacterMovementComponent::GetAirControl(float DeltaTime, float TickAirControl, const FVector& FallAcceleration)
{
    if (bBlockAirControlWhileFalling && MinFallingHeightFromFloor > 0.f)
    {
        /* 가만히 있다가 h만큼 떨어졌을 때의 속도 = sqrt(2 * g * h). 원작 값(중력 배율 1.6, 80 cm)이면 약 500 cm/s */
        const float CutoffFallSpeed = FMath::Sqrt(2.f * FMath::Abs(GetGravityZ()) * MinFallingHeightFromFloor);
        if (Velocity.Z < -CutoffFallSpeed)
        {
            return FVector::ZeroVector;
        }
    }

    return Super::GetAirControl(DeltaTime, TickAirControl, FallAcceleration);
}

void UROPCharacterMovementComponent::UpdateFallTracking(const FVector& OldLocation)
{
    if (!UpdatedComponent)
    {
        return;
    }

    /* 줄에 끌려 날아가는 동안은 떨어지는 것이 아니다. 세면 낙하 Ability가 날아가는 동작을 끊는다.
       도착한 뒤에도 공중이면 그 높이부터 센다 */
    if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireFly | EROPMovementInputFlags::WireSmash))
    {
        bTrackingFall = false;
        bFallStartSent = false;
        return;
    }

    const double CurrentZ = UpdatedComponent->GetComponentLocation().Z;

    if (IsFalling())
    {
        if (!bTrackingFall)
        {
            bTrackingFall = true;
            bFallStartSent = false;
            FallApexZ = FMath::Max(OldLocation.Z, CurrentZ);
        }
        else
        {
            FallApexZ = FMath::Max(FallApexZ, CurrentZ);
        }

        /* 바닥이 충분히 멀어진 이동에서 한 번만 알린다. 낮은 턱이면 끝까지 보내지 않는다 */
        if (!bFallStartSent && WireSmashFallGraceTime <= 0.f && !HasFloorWithin(MinFallingHeightFromFloor))
        {
            bFallStartSent = true;

            if (CVarROPDebugFalling.GetValueOnGameThread() != 0)
            {
                UE_LOG(LogROPAbility, Log, TEXT("Falling %s | FallStart z=%.1f apex=%.1f"), *ROPComboNetDebug::Describe(CharacterOwner), CurrentZ, FallApexZ);
            }

            SendMovementGameplayEvent(ROPGameplayTags::Event_Character_Movement_FallStart, 0.f);
        }

        return;
    }

    if (!bTrackingFall)
    {
        return;
    }

    /* 낙하 모드가 끝났다 */
    const bool bNotify = bFallStartSent;
    const float FallHeight = static_cast<float>(FMath::Max(0.0, FallApexZ - CurrentZ));

    bTrackingFall = false;
    bFallStartSent = false;

    if (CVarROPDebugFalling.GetValueOnGameThread() != 0)
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | %s height=%.1f mode=%d"), *ROPComboNetDebug::Describe(CharacterOwner),
            bNotify ? TEXT("Landed") : TEXT("ShortFall (no event)"), FallHeight, static_cast<int32>(MovementMode.GetValue()));
    }

    if (bNotify)
    {
        SendMovementGameplayEvent(ROPGameplayTags::Event_Character_Movement_Landed, FallHeight);
    }
}

void UROPCharacterMovementComponent::UpdateUnstuck(float DeltaSeconds)
{
    if (!UpdatedComponent || !CharacterOwner || UnstuckTime <= 0.f || CVarROPUnstuck.GetValueOnGameThread() == 0)
    {
        return;
    }

    /* 플레이어가 직접 걸으려는 중일 때만 (루트 모션 동작, 피격 / 착지, 기절, 줄에 끌려가는 중은 제외).
       HasAnimRootMotion은 이 시점에 이미 비워져 있어서 재생 중인 몽타주로 본다 */
    const bool bTryingToWalk = CharacterOwner->IsPlayerControlled()
        && (IsMovingOnGround() || IsFalling())
        && !Acceleration.IsNearlyZero()
        && !CharacterOwner->IsPlayingRootMotion()
        && !IsReacting()
        && !IsIncapacitated()
        && GetMaxSpeed() > 0.f
        && !EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireFly | EROPMovementInputFlags::WireSmash);

    const FVector Location = UpdatedComponent->GetComponentLocation();
    if (!bTryingToWalk || FVector::DistSquared(Location, UnstuckAnchor) > FMath::Square(UnstuckRadius))
    {
        UnstuckAnchor = Location;
        UnstuckElapsed = 0.f;
        return;
    }

    UnstuckElapsed += DeltaSeconds;

    /* 조작 중인 머신이 정한다. 서버는 원격 플레이어의 끼인 시간만 재 두고 요청이 오면 확인에 쓴다 */
    if (CharacterOwner->IsLocallyControlled() && UnstuckElapsed >= UnstuckTime)
    {
        UnstuckElapsed = 0.f;
        bUnstuckRequested = IsOverGap(Location);
    }
}

void UROPCharacterMovementComponent::ExecuteUnstuck()
{
    if (!UpdatedComponent || !CharacterOwner)
    {
        return;
    }

    const FVector Location = UpdatedComponent->GetComponentLocation();

    /* 서버 : 원격 플레이어의 요청이면 서버에서도 끼여 있었는지 본다. 클라이언트는 이동을 합칠 때 다시 계산하면서
       머문 시간이 더 빨리 쌓이므로 여유 있게 본다 */
    if (CharacterOwner->HasAuthority() && !CharacterOwner->IsLocallyControlled()
        && (UnstuckElapsed < UnstuckTime * 0.3f || !IsOverGap(Location)))
    {
        UE_LOG(LogROPAbility, Log, TEXT("Unstuck %s | REFUSED (not stuck on the server, elapsed %.2f)"), *ROPComboNetDebug::Describe(CharacterOwner), UnstuckElapsed);
        return;
    }

    /* 못 찾았으면 UnstuckTime 뒤에 다시 요청한다 */
    UnstuckElapsed = 0.f;

    FVector NewLocation;
    if (!FindUnstuckLocation(NewLocation))
    {
        UE_LOG(LogROPAbility, Verbose, TEXT("Unstuck %s | no floor found near %s"), *ROPComboNetDebug::Describe(CharacterOwner), *Location.ToCompactString());
        return;
    }

    UE_LOG(LogROPAbility, Log, TEXT("Unstuck %s | %s -> %s (move %.0f, up %.0f)"), *ROPComboNetDebug::Describe(CharacterOwner),
        *Location.ToCompactString(), *NewLocation.ToCompactString(), FVector::Dist2D(Location, NewLocation), NewLocation.Z - Location.Z);

    UpdatedComponent->SetWorldLocation(NewLocation, false, nullptr, ETeleportType::TeleportPhysics);
    bJustTeleported = true;
    Velocity.Z = 0.f;
    SetMovementMode(MOVE_Walking);
    UnstuckAnchor = NewLocation;
}

bool UROPCharacterMovementComponent::IsOverGap(const FVector& Location) const
{
    const UWorld* World = GetWorld();
    if (!World || !UpdatedComponent || !CharacterOwner)
    {
        return false;
    }

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPUnstuckGap), false, CharacterOwner);
    FCollisionResponseParams ResponseParams;
    InitCollisionParams(QueryParams, ResponseParams);
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

    const FVector End = Location - FVector(0.0, 0.0, CharacterOwner->GetSimpleCollisionHalfHeight() + UnstuckGapDepth);
    return !World->LineTraceTestByChannel(Location, End, UpdatedComponent->GetCollisionObjectType(), QueryParams, ResponseParams);
}

bool UROPCharacterMovementComponent::FindUnstuckLocation(FVector& OutLocation) const
{
    const UWorld* World = GetWorld();
    if (!World || !UpdatedComponent || !CharacterOwner)
    {
        return false;
    }

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPUnstuck), false, CharacterOwner);
    FCollisionResponseParams ResponseParams;
    InitCollisionParams(QueryParams, ResponseParams);

    /* 다른 캐릭터는 보지 않는다 (위치가 서버와 클라이언트에서 지연만큼 달라 결과가 갈린다) */
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

    /* 지금 닿아 있는 바위가 걸리지 않게 캡슐을 조금 줄여서 쓸어 본다 */
    constexpr float Shrink = 2.f;
    const float Radius = CharacterOwner->GetSimpleCollisionRadius() - Shrink;
    const float HalfHeight = CharacterOwner->GetSimpleCollisionHalfHeight() - Shrink;
    const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    const ECollisionChannel Channel = UpdatedComponent->GetCollisionObjectType();

    /* 1. 위로 올라갈 공간 */
    const FVector Start = UpdatedComponent->GetComponentLocation();
    FVector Raised = Start + FVector(0.0, 0.0, UnstuckMaxHeight);
    FHitResult Hit;
    if (World->SweepSingleByChannel(Hit, Start, Raised, FQuat::Identity, Channel, Capsule, QueryParams, ResponseParams))
    {
        if (Hit.bStartPenetrating)
        {
            return false;
        }
        Raised = Hit.Location;
    }

    /* 2. 가까운 거리부터, 같은 거리에서는 누른 방향부터 */
    constexpr float DistanceStep = 10.f;
    constexpr float MinDistance = 20.f;
    const float Angles[] = { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f };
    const FVector InputDirection = Acceleration.GetSafeNormal2D();

    for (float Distance = MinDistance; Distance <= UnstuckSearchDistance; Distance += DistanceStep)
    {
        for (const float Angle : Angles)
        {
            const FVector Side = Raised + InputDirection.RotateAngleAxis(Angle, FVector::UpVector) * Distance;

            /* 가는 길이 막혀 있으면 벽 너머다 */
            if (World->SweepTestByChannel(Raised, Side, FQuat::Identity, Channel, Capsule, QueryParams, ResponseParams))
            {
                continue;
            }

            /* 내려놓을 바닥 */
            const FVector Down(Side.X, Side.Y, Start.Z - UnstuckMaxHeight);
            if (!World->SweepSingleByChannel(Hit, Side, Down, FQuat::Identity, Channel, Capsule, QueryParams, ResponseParams) || Hit.bStartPenetrating)
            {
                continue;
            }

            /* 줄인 만큼과 엔진이 띄우는 바닥 간격을 더해 놓는다 */
            const FVector Candidate = Hit.Location + FVector(0.0, 0.0, Shrink + MIN_FLOOR_DIST);
            FFindFloorResult Floor;
            FindFloor(Candidate, Floor, false);
            if (!Floor.IsWalkableFloor())
            {
                continue;
            }

            /* 틈의 반대쪽에 다시 걸치지 않게 */
            if (IsOverGap(Candidate))
            {
                continue;
            }

            OutLocation = Candidate;
            return true;
        }
    }

    return false;
}

bool UROPCharacterMovementComponent::HasFloorWithin(float Distance) const
{
    const UWorld* World = GetWorld();
    if (!World || !UpdatedComponent || !CharacterOwner)
    {
        return false;
    }

    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPFallFloorCheck), false, CharacterOwner);
    FCollisionResponseParams ResponseParams;
    InitCollisionParams(QueryParams, ResponseParams);

    /* 다른 캐릭터는 바닥으로 치지 않는다 (위치가 서버와 클라이언트에서 지연만큼 달라 판단이 갈린다) */
    ResponseParams.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);

    /* 캡슐 모양 그대로 아래로 쓸어 본다. 중심 아래로 선 하나만 쏘면 캡슐 가장자리가 걸칠 턱(계단 옆으로 내려설 때의 아래 칸)을 놓쳐
       20~40 cm짜리 낙하에도 낙하 시작을 알렸다 (2026-12-19 로그). 반지름은 옆에 붙은 벽이 걸리지 않을 만큼만(2 cm) 줄인다.
       (90%로 줄였을 때는 캡슐 테두리로 아래 칸 모서리에 걸치는 경우를 여전히 놓쳤다) */
    const float FullRadius = CharacterOwner->GetSimpleCollisionRadius();
    const float Radius = FMath::Max(FullRadius - 2.f, FullRadius * 0.5f);
    const float HalfHeight = FMath::Max(CharacterOwner->GetSimpleCollisionHalfHeight(), Radius);
    const FVector Start = UpdatedComponent->GetComponentLocation();
    const FVector End = Start - FVector(0.0, 0.0, Distance);

    FHitResult Hit;
    return World->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, UpdatedComponent->GetCollisionObjectType(),
        FCollisionShape::MakeCapsule(Radius, HalfHeight), QueryParams, ResponseParams);
}

void UROPCharacterMovementComponent::UpdateSafeGroundTracking()
{
    const UWorld* World = GetWorld();
    if (!World || !UpdatedComponent || !CharacterOwner || !CharacterOwner->IsPlayerControlled())
    {
        return;
    }

    const double Now = World->GetTimeSeconds();
    if (LastSafeGroundRecordTime >= 0.0 && Now - LastSafeGroundRecordTime < SafeGroundRecordInterval)
    {
        return;
    }

    /* 걸을 수 있는 바닥에 서 있고, 쓰러져 있지 않을 때만 */
    if (!IsMovingOnGround() || !CurrentFloor.IsWalkableFloor() || IsIncapacitated())
    {
        return;
    }

    /* 지금 움직이고 있는 바닥(승강기 등)은 나중에 그 자리에 없을 수 있다.
       모빌리티가 Movable인지로 거르면 안 된다 : 고정된 바닥인데 Movable로 놓인 메시가 흔하다
       (2026-12-20 시험 맵의 Floor가 Movable이라 평지에서는 기록이 하나도 안 됐다) */
    const UPrimitiveComponent* FloorComponent = CurrentFloor.HitResult.GetComponent();
    if (!FloorComponent || !FloorComponent->GetComponentVelocity().IsNearlyZero(1.f))
    {
        return;
    }

    SafeGroundRecords[1] = SafeGroundRecords[0];
    SafeGroundRecords[0].Location = UpdatedComponent->GetComponentLocation();
    SafeGroundRecords[0].Rotation = UpdatedComponent->GetComponentRotation();
    SafeGroundRecords[0].bValid = true;
    LastSafeGroundRecordTime = Now;
}

bool UROPCharacterMovementComponent::GetLastSafeGroundTransform(FVector& OutLocation, FRotator& OutRotation) const
{
    const FSafeGroundRecord& Record = SafeGroundRecords[1].bValid ? SafeGroundRecords[1] : SafeGroundRecords[0];
    if (!Record.bValid)
    {
        return false;
    }

    OutLocation = Record.Location;
    OutRotation = Record.Rotation;
    return true;
}

void UROPCharacterMovementComponent::SendMovementGameplayEvent(const FGameplayTag& EventTag, float Magnitude) const
{
    IAbilitySystemInterface* AbilitySystemInterface = Cast<IAbilitySystemInterface>(CharacterOwner);
    UAbilitySystemComponent* ASC = AbilitySystemInterface ? AbilitySystemInterface->GetAbilitySystemComponent() : nullptr;
    if (nullptr == ASC)
    {
        return;
    }

    FGameplayEventData Payload;
    Payload.EventTag = EventTag;
    Payload.Instigator = CharacterOwner;
    Payload.Target = CharacterOwner;
    Payload.EventMagnitude = Magnitude;

    ASC->HandleGameplayEvent(EventTag, &Payload);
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

bool UROPCharacterMovementComponent::IsReacting() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Reaction);
}

bool UROPCharacterMovementComponent::IsIncapacitated() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Incapacitated);
}

bool UROPCharacterMovementComponent::IsImmobile() const
{
    return EnumHasAnyFlags(MovementStateFlags, EROPMovementStateFlags::Immobile);
}

bool UROPCharacterMovementComponent::IsServerRemotePlayer() const
{
    return CharacterOwner && CharacterOwner->HasAuthority() && CharacterOwner->IsPlayerControlled() && !CharacterOwner->IsLocallyControlled();
}

void UROPCharacterMovementComponent::AddKnockbackAllowance(float Distance, float Duration)
{
    const UWorld* World = GetWorld();
    if (nullptr == World || Distance <= 0.f)
    {
        return;
    }

    const double Now = World->GetTimeSeconds();
    const bool bActive = Now <= KnockbackPositionAllowanceEndTime;
    const float RemainingAllowance = bActive ? KnockbackPositionAllowance : 0.f;

    /* 걷던 속도가 남거나 몬스터와 겹쳐 생기는 차이까지 받아들일 여유(cm). 연속으로 맞아도 쌓이지 않는다 */
    constexpr float AllowanceMargin = 100.f;
    KnockbackPositionAllowance = FMath::Max(RemainingAllowance, AllowanceMargin) + Distance;

    const double NewEndTime = Now + Duration + KnockbackPositionAllowanceTime;
    KnockbackPositionAllowanceEndTime = bActive ? FMath::Max(KnockbackPositionAllowanceEndTime, NewEndTime) : NewEndTime;
}

void UROPCharacterMovementComponent::SetHitReactRootMotionScale(const UAnimMontage* Montage, float Scale)
{
    HitReactScaleMontage = Montage;
    HitReactRootMotionScale = FMath::Max(0.f, Scale);

    /* 서버의 원격 플레이어 : 몽타주가 움직이는 거리만큼 클라이언트 위치를 받아들인다.
       서버의 몽타주가 지연만큼 앞서 있어 이동마다 서로 다른 구간을 움직인다. 어긋남의 합은 많아야 두 배다 */
    if (Montage && Montage->HasRootMotion() && IsServerRemotePlayer())
    {
        constexpr int32 NumSteps = 20;
        const float StepLength = Montage->GetPlayLength() / NumSteps;
        const FAnimExtractContext ExtractContext(0.0, true);

        float MontageDistance = 0.f;
        for (int32 Step = 0; Step < NumSteps; ++Step)
        {
            const FTransform StepMotion = Montage->ExtractRootMotionFromTrackRange(StepLength * Step, StepLength * (Step + 1), ExtractContext);
            MontageDistance += StepMotion.GetTranslation().Size2D();
        }

        AddKnockbackAllowance(MontageDistance * HitReactRootMotionScale * 2.f, Montage->GetPlayLength());
    }
}

void UROPCharacterMovementComponent::ClearHitReactRootMotionScale()
{
    HitReactScaleMontage.Reset();
    HitReactRootMotionScale = 1.f;

    HitReactKnockbackVelocity = FVector::ZeroVector;
    HitReactKnockbackTimeRemaining = 0.f;
}

void UROPCharacterMovementComponent::SetHitReactKnockback(const FVector& Knockback, float Duration)
{
    /* 서버의 원격 플레이어 : 직접 밀지 않는다. 클라이언트는 왕복 지연만큼 늦게 밀리므로 서버도 밀면 어긋남이 두 배가 된다.
       대신 밀리는 거리만큼 클라이언트 위치를 받아들인다 (ServerExceedsAllowablePositionError) */
    if (IsServerRemotePlayer())
    {
        HitReactKnockbackVelocity = FVector::ZeroVector;
        HitReactKnockbackTimeRemaining = 0.f;

        if (Duration > 0.f)
        {
            AddKnockbackAllowance(Knockback.Size2D(), Duration);
        }
        return;
    }

    HitReactKnockbackVelocity = Duration > 0.f ? Knockback / Duration : FVector::ZeroVector;
    HitReactKnockbackTimeRemaining = Knockback.IsNearlyZero() ? 0.f : FMath::Max(0.f, Duration);
}

void UROPCharacterMovementComponent::ApplyPlayerKnockback(float DeltaSeconds)
{
    if (HitReactKnockbackTimeRemaining <= 0.f || DeltaSeconds < MIN_TICK_TIME || nullptr == CharacterOwner || !CharacterOwner->IsPlayerControlled())
    {
        return;
    }

    /* 남은 시간만큼만 밀어 거리가 프레임 시간에 따라 달라지지 않게 한다 */
    const float StepTime = FMath::Min(DeltaSeconds, HitReactKnockbackTimeRemaining);
    HitReactKnockbackTimeRemaining -= StepTime;

    /* 걷기와 같은 방식(경사, 턱, 벽 미끄러짐)으로 움직인다. 공중에서는 밀지 않는다 */
    if (IsMovingOnGround())
    {
        MoveAlongFloor(HitReactKnockbackVelocity, StepTime);
        bForceNextFloorCheck = true;
    }
}

void UROPCharacterMovementComponent::OnMoveAutonomous_MovementInputUpdate(const FROPCharacterNetworkMoveData& InNetworkMoveData)
{
    MovementInputFlags = InNetworkMoveData.MovementInputFlags;

    /* 서버 : 클라이언트의 Reaction 입력 플래그가 처음 실린 이동.
       클라이언트는 낙하가 시작된 이동을 계산한 뒤에 하던 행동을 끊으므로, 이 플래그는 "행동을 끊은 뒤의 첫 이동"에 실린다.
       서버의 낙하 Ability가 이 이동을 처리하기 직전에 행동을 끊으면 클라이언트와 같은 이동이 된다
       (서버 자신의 낙하 감지는 턱 모서리에서 이동 한두 개 어긋날 수 있다 : 2026-12-19 지연 로그, 대시 중 낙하 40 cm) */
    if (CharacterOwner && CharacterOwner->HasAuthority() && !CharacterOwner->bClientUpdating)
    {
        const bool bReactionInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Reaction);
        const bool bStarted = bReactionInput && !bServerPrevReactionInput;
        bServerPrevReactionInput = bReactionInput;

        if (bStarted)
        {
            OnServerReactionInputStarted.Broadcast();
        }

        const bool bWireFlyInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireFly);
        const bool bWireFlyStarted = bWireFlyInput && !bServerPrevWireFlyInput;
        const bool bWireFlyStopped = !bWireFlyInput && bServerPrevWireFlyInput;
        bServerPrevWireFlyInput = bWireFlyInput;

        if (bWireFlyStarted)
        {
            OnServerWireFlyInputStarted.Broadcast();
        }
        else if (bWireFlyStopped)
        {
            /* 클라이언트가 멈춘 뒤의 첫 이동. 같은 이동에서 멈춘다 */
            bServerWireFlyPending = false;
            EndWireFly();
        }

        const bool bWireSmashInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireSmash);
        const bool bWireSmashStarted = bWireSmashInput && !bServerPrevWireSmashInput;
        bServerPrevWireSmashInput = bWireSmashInput;

        if (bWireSmashStarted)
        {
            OnServerWireSmashInputStarted.Broadcast();
        }
    }
}

void UROPCharacterMovementComponent::OnMoveAutonomous_FacingUpdate(const FROPCharacterNetworkMoveData& InNetworkMoveData)
{
    /* 서버가 원격 플레이어의 이동을 처리할 때만. (클라이언트의 재실행에서는 하지 않는다) */
    if (!CharacterOwner || !UpdatedComponent || !CharacterOwner->HasAuthority() || CharacterOwner->bClientUpdating)
    {
        return;
    }

    if (CVarROPNetClientFacing.GetValueOnGameThread() == 0)
    {
        return;
    }

    FRotator Rotation = UpdatedComponent->GetComponentRotation();
    if (FMath::IsNearlyZero(FRotator::NormalizeAxis(Rotation.Yaw - InNetworkMoveData.StartYaw), 0.01f))
    {
        return;
    }

    Rotation.Yaw = InNetworkMoveData.StartYaw;
    MoveUpdatedComponent(FVector::ZeroVector, Rotation, false);
}

void UROPCharacterMovementComponent::ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds)
{
    UpdateMoveCancelInput(InputVector);
    UpdateWireSmashInput();

    /* 끼인 자리에서 빠져나오는 이동 하나에만 켠다 */
    SetMovementInputFlag(EROPMovementInputFlags::Unstuck, bUnstuckRequested && !InputVector.IsNearlyZero());
    bUnstuckRequested = false;

    /* 질주 입력은 이 머신이 보기에 질주가 막혀 있지 않을 때만 이동에 싣는다.
       탈진이 풀리는 순간은 서버가 먼저 안다 (태그가 복제로 온다). 입력을 그대로 실어 보내면 서버만 먼저 질주를 시작해
       왕복 지연 동안 서버가 더 빨리 달린다 (보정 최대 약 50 cm). 막혀 보이는 동안 입력을 빼 두면,
       이 머신에서 탈진이 풀린 이동부터 양쪽이 함께 질주를 시작한다. (서버는 자기 쪽 차단도 그대로 검사한다) */
    SetMovementInputFlag(EROPMovementInputFlags::Sprint, HasAnyTagForInputFlag(EROPMovementInputFlags::Sprint) && !IsSprintBlocked());

    Super::ControlledCharacterMove(InputVector, DeltaSeconds);
}

void UROPCharacterMovementComponent::UpdateMoveCancelInput(const FVector& InputVector)
{
    bool bMoveCancel = false;

    if (!InputVector.IsNearlyZero())
    {
        if (UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(BoundAbilitySystemComponent.Get()))
        {
            bMoveCancel = ASC->EndAbilitiesInMoveWindow();
        }
    }

    /* 가드 키가 눌려 있고 동작의 가드 구간이 열려 있으면 동작을 끝낸다. 이번 이동부터 가드 상태가 된다 (이동 입력이 없어도 된다) */
    bool bGuardCancel = false;

    if (!bMoveCancel && EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Guard))
    {
        if (UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(BoundAbilitySystemComponent.Get()))
        {
            bGuardCancel = ASC->EndAbilitiesInGuardWindow();
        }
    }

    /* 끝낸 이동 하나에만 켠다 (다음 이동에서는 구간이 열린 어빌리티가 없으므로 꺼진다) */
    SetMovementInputFlag(EROPMovementInputFlags::MoveCancel, bMoveCancel);
    SetMovementInputFlag(EROPMovementInputFlags::GuardCancel, bGuardCancel);
}

void UROPCharacterMovementComponent::OnMoveAutonomous_MoveCancel(const FVector& NewAccel)
{
    /* 서버가 원격 플레이어의 이동을 처리할 때만. (클라이언트의 재실행에서는 하지 않는다 : 그 머신은 이미 끝냈다) */
    if (!CharacterOwner || !CharacterOwner->HasAuthority() || CharacterOwner->bClientUpdating)
    {
        return;
    }

    const UWorld* World = GetWorld();
    const double Now = World ? World->GetTimeSeconds() : 0.0;

    /* 이번 이동에 실려 온 요청 / 앞선 이동의 요청을 아직 처리하지 못해 기다리는 중 */
    const bool bMoveRequested = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::MoveCancel) && !NewAccel.IsNearlyZero();
    const bool bGuardRequested = !bMoveRequested && EnumHasAllFlags(MovementInputFlags, EROPMovementInputFlags::GuardCancel | EROPMovementInputFlags::Guard);
    const bool bRequested = bMoveRequested || bGuardRequested;
    const bool bWaiting = PendingMoveCancelExpireTime >= 0.0 && Now <= PendingMoveCancelExpireTime;
    if (!bRequested && !bWaiting)
    {
        if (PendingMoveCancelExpireTime >= 0.0 && ROPComboNetDebug::IsEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | MoveCancel IGNORED (move window did not open within the wait time)"), *ROPComboNetDebug::Describe(CharacterOwner));
        }

        PendingMoveCancelExpireTime = -1.0;
        return;
    }

    UROPAbilitySystemComponent* ASC = Cast<UROPAbilitySystemComponent>(BoundAbilitySystemComponent.Get());
    if (bRequested)
    {
        PendingCancelInput = bGuardRequested ? EROPMovementInputFlags::GuardCancel : EROPMovementInputFlags::MoveCancel;
    }

    const bool bEnded = ASC && (PendingCancelInput == EROPMovementInputFlags::GuardCancel ? ASC->EndAbilitiesInGuardWindow() : ASC->EndAbilitiesInMoveWindow());

    if (bEnded)
    {
        if (!bRequested && ROPComboNetDebug::IsEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | MoveCancel RESOLVED (window opened after wait)"), *ROPComboNetDebug::Describe(CharacterOwner));
        }

        /* 이동 입력으로 동작을 끝낸 직후에는 잠시 클라이언트 위치를 받아들인다.
            - 기다렸다 끝낸 경우 : 서버가 이동 한두 개 늦게 걷기 시작해 가속 동안 2 ~ 7 cm 벌어진다
            - 바로 끝낸 경우 : 서버의 몽타주가 클라이언트보다 이동 하나쯤 뒤에 있었다면(동작을 보관했다 시작한 경우 등)
              같은 이동에서 끝내도 루트 모션이 그만큼 덜 재생돼 약 2 cm 남는다. 동작 중에는 위치 채택이 메우지만
              끝나는 순간 태그가 빠져 보정이 났다 (2026-12-19 지연 로그 : 강착지 -> 선입력 대시 -> 이동으로 끝냄) */
        MoveCancelLeniencyEndTime = Now + MoveCancelLeniencyTime;

        PendingMoveCancelExpireTime = -1.0;
        return;
    }

    /* 서버의 구간이 아직 열리지 않았다. 서버의 몽타주가 클라이언트보다 조금 뒤에 있을 수 있다
       (이동 계산 도중에 시작한 루트 모션 몽타주는 클라이언트 쪽이 한 틱 앞선다 : 2026-12-19 강착지 지연 로그.
        요청은 끝낸 이동 하나에만 실리므로 그대로 버리면 서버만 동작을 끝까지 재생해 위치가 크게 벌어진다).
       잠시 기다렸다가 구간이 열리는 이동에서 끝낸다 */
    if (bRequested)
    {
        PendingMoveCancelExpireTime = Now + MoveCancelWindowWaitTime;

        if (ROPComboNetDebug::IsEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | MoveCancel HOLD (move window not open yet, wait %.2f s)"), *ROPComboNetDebug::Describe(CharacterOwner), MoveCancelWindowWaitTime);
        }
    }
}

void UROPCharacterMovementComponent::OnPostUpdateMoveStateFlags()
{
	EROPMovementStateFlags NewActiveFlags = EROPMovementStateFlags::None;

	if (IsSprintMoving())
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

    const bool bIsAuthority = (ROLE_Authority == GetOwnerRole());

    /* Incapacitated(기절·사망) : Action과 같은 방식. 입력 플래그를 따르되 서버는 자신의 태그로도 검사한다.
       이 상태면 질주·가드·포커스 상태가 모두 꺼진다 */
    const bool bIncapacitatedInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Incapacitated);
    const bool bIncapacitatedForcedByServer = bIsAuthority
        && (HasOwnerGameplayTag(ROPGameplayTags::State_Downed) || HasOwnerGameplayTag(ROPGameplayTags::State_Dead));
    const bool bIncapacitated = bIncapacitatedInput || bIncapacitatedForcedByServer;
    if (bIncapacitated)
    {
        NewStateFlags |= EROPMovementStateFlags::Incapacitated;
    }

    /* Immobile(이동 정지, 상호작용 등) : 같은 방식. 질주·가드는 함께 붙는 State.Action이 끈다 */
    const bool bImmobileInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Immobile);
    const bool bImmobileForcedByServer = bIsAuthority && HasOwnerGameplayTag(ROPGameplayTags::State_Movement_Immobile);
    if (bImmobileInput || bImmobileForcedByServer)
    {
        NewStateFlags |= EROPMovementStateFlags::Immobile;
    }

    /* Action : 조작 중인 클라이언트가 보낸 입력 플래그를 따른다.
       서버는 자신의 ASC 태그로도 검사해서, 클라이언트가 플래그를 빼고 보내도 느린 속도로 계산한다.
       (AI가 조작하는 몬스터는 입력 플래그가 없으므로 이 서버 검사만으로 적용된다) */
    const bool bActionInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Action);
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

    /* Reaction : Action과 같은 방식. 반응 중 (낙하·착지 등).
       속도 제한은 없지만 아래에서 가드·질주 상태를 끈다. */
    const bool bReactionInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Reaction);
    const bool bReactionForcedByServer = bIsAuthority && HasOwnerGameplayTag(ROPGameplayTags::State_Reaction);
    const bool bReaction = bReactionInput || bReactionForcedByServer;
    if (bReaction)
    {
        NewStateFlags |= EROPMovementStateFlags::Reaction;
    }

    /* Guard : Action과 같은 방식. 입력 플래그를 따르되 서버는 자신의 태그로도 검사한다.
       행동 중이거나 전신 어빌리티 실행 중에는 가드 이동 상태가 되지 않는다. */
    const bool bGuardInput = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Guard);
    const bool bGuardForcedByServer = bIsAuthority && HasOwnerGameplayTag(ROPGameplayTags::State_Guard_InputPress);
    const bool bGuard = (bGuardInput || bGuardForcedByServer) && !bAction && !bUseAbility && !bReaction && !bIncapacitated;
    if (bGuard)
    {
        NewStateFlags |= EROPMovementStateFlags::Guard;
    }

    /* Sprint : 입력이 켜져 있고, 행동/전신 어빌리티/가드 중이 아니고, 질주 차단 태그가 없을 때만 실제 질주 상태가 된다.
       행동/전신 어빌리티/가드 중에는 질주 상태 자체가 꺼지므로 스태미나 소모 등 질주에 딸린 처리도 함께 멈춘다.
       질주 어빌리티는 끝나지 않으므로, 질주 키를 누른 채 가드를 풀면 바로 질주로 돌아간다. */
    const bool bSprint = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Sprint) && !bAction && !bUseAbility && !bReaction && !bGuard && !bIncapacitated && !IsSprintBlocked();
    if (bSprint)
    {
        NewStateFlags |= EROPMovementStateFlags::Sprint;
    }

    /* Focus(타겟잠금) : 입력 플래그가 켜져 있고, 이 머신의 타겟잠금 컴포넌트에 대상이 있을 때만.
       (조작 중인 머신 = 자기가 고른 대상, 서버 = 검증해 받은 대상) 질주 중에는 이동 방향으로 달린다. */
    FVector TargetLockLocation;
    if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Focus) && !bSprint && !bIncapacitated && GetTargetLockLocation(TargetLockLocation))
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

void UROPCharacterMovementComponent::BeginWireFly(const TSharedPtr<FRootMotionSource>& FlyForce, const FVector& EndLocation)
{
    EndWireFly();

    WireFlySourceID = ApplyRootMotionSource(FlyForce);
    WireFlyEndLocation = EndLocation;

    if (CharacterOwner && CharacterOwner->IsLocallyControlled())
    {
        SetMovementInputFlag(EROPMovementInputFlags::WireFly, true);
    }
}

void UROPCharacterMovementComponent::EndWireFly()
{
    if (WireFlySourceID != 0)
    {
        RemoveRootMotionSourceByID(WireFlySourceID);
        WireFlySourceID = 0;
    }
    bWireFlyBlocked = false;
    WireFlyEndLocation = FVector::ZeroVector;

    if (CharacterOwner && CharacterOwner->IsLocallyControlled())
    {
        SetMovementInputFlag(EROPMovementInputFlags::WireFly, false);
    }
}

bool UROPCharacterMovementComponent::IsWireFlying()
{
    /* 다른 플레이어의 화면에는 Root Motion Source가 없다. 서버가 알려 준 도착점이 있는지로 안다 */
    if (CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
    {
        return !WireFlyEndLocation.IsZero();
    }

    return WireFlySourceID != 0 && GetRootMotionSourceByID(WireFlySourceID).IsValid();
}

void UROPCharacterMovementComponent::BeginWireSmash(const UAnimMontage* Montage, float FallTime)
{
    bWireSmashing = true;
    WireSmashMontage = Montage;
    WireSmashFallTime = FallTime;

    if (CharacterOwner && CharacterOwner->IsLocallyControlled())
    {
        SetMovementInputFlag(EROPMovementInputFlags::WireSmash, true);
    }
}

void UROPCharacterMovementComponent::EndWireSmash()
{
    if (!bWireSmashing)
    {
        return;
    }
    bWireSmashing = false;

    if (CharacterOwner && CharacterOwner->IsLocallyControlled())
    {
        SetMovementInputFlag(EROPMovementInputFlags::WireSmash, false);
    }
}

const FAnimMontageInstance* UROPCharacterMovementComponent::GetWireSmashMontageInstance() const
{
    const FAnimMontageInstance* MontageInstance = CharacterOwner ? CharacterOwner->GetRootMotionAnimMontageInstance() : nullptr;
    return (MontageInstance && WireSmashMontage.IsValid() && MontageInstance->Montage == WireSmashMontage.Get()) ? MontageInstance : nullptr;
}

void UROPCharacterMovementComponent::UpdateWireSmashInput()
{
    if (!EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireSmash))
    {
        return;
    }

    const FAnimMontageInstance* MontageInstance = GetWireSmashMontageInstance();
    if (!MontageInstance || MontageInstance->GetPosition() >= WireSmashFallTime)
    {
        SetMovementInputFlag(EROPMovementInputFlags::WireSmash, false);
    }
}

void UROPCharacterMovementComponent::UpdateWireSmashMode(float DeltaSeconds)
{
    const bool bReplay = CharacterOwner->bClientUpdating;
    if (!bReplay)
    {
        WireSmashFallGraceTime = FMath::Max(0.f, WireSmashFallGraceTime - DeltaSeconds);
    }

    /* 서버는 자기도 그 동작을 하고 있을 때만 표시를 따른다. 표시는 이동 기록에 실리므로 재실행은 그대로 따르면 된다 */
    if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireSmash) && (bWireSmashing || bReplay))
    {
        if (MovementMode != MOVE_Flying)
        {
            SetMovementMode(MOVE_Flying);
        }
        return;
    }

    if (MovementMode != MOVE_Flying || bCheatFlying)
    {
        return;
    }

    /* 내려찍는 속도는 이어 간다. 동작이 끊겼으면 그 자리에서 떨어진다 (원작 OnStop) */
    const bool bSmashingDown = GetWireSmashMontageInstance() != nullptr;
    SetMovementMode(MOVE_Falling);
    if (!bSmashingDown)
    {
        Velocity = FVector::ZeroVector;
    }
    if (!bReplay)
    {
        WireSmashFallGraceTime = bSmashingDown ? 0.3f : 0.f;
    }
}

void UROPCharacterMovementComponent::MoveSmooth(const FVector& InVelocity, const float DeltaSeconds, FStepDownResult* OutStepDownResult)
{
    FVector MoveVelocity = InVelocity;

    /* 도착점만 먼저 받고 아직 움직이지 않는 동안(속도 0)은 건드리지 않는다 */
    if (!WireFlyEndLocation.IsZero() && !InVelocity.IsNearlyZero(1.0) && DeltaSeconds > UE_SMALL_NUMBER
        && CharacterOwner && CharacterOwner->GetLocalRole() == ROLE_SimulatedProxy)
    {
        /* 이번에 도착점에 닿거나 지나칠 거리면 도착점까지만 간다 */
        const FVector Remaining = WireFlyEndLocation - UpdatedComponent->GetComponentLocation();
        const double RemainingForward = Remaining | InVelocity.GetSafeNormal2D();
        if (RemainingForward <= InVelocity.Size2D() * DeltaSeconds)
        {
            MoveVelocity = Remaining / DeltaSeconds;
        }
    }

    Super::MoveSmooth(MoveVelocity, DeltaSeconds, OutStepDownResult);
}

void UROPCharacterMovementComponent::TickCharacterPose(float DeltaTime)
{
    /* 이번 틱에 몽타주가 끝날 수 있어 먼저 확인한다 */
    const FAnimMontageInstance* MontageInstance = CharacterOwner ? CharacterOwner->GetRootMotionAnimMontageInstance() : nullptr;
    const bool bHitReactMontage = MontageInstance && HitReactScaleMontage.IsValid() && MontageInstance->Montage == HitReactScaleMontage.Get();

    Super::TickCharacterPose(DeltaTime);

    if (false == bHitReactMontage || HitReactKnockbackTimeRemaining <= 0.f || DeltaTime < MIN_TICK_TIME || nullptr == CharacterOwner || nullptr == CharacterOwner->GetMesh() || CharacterOwner->IsPlayerControlled())
    {
        return;
    }

    const float StepTime = FMath::Min(DeltaTime, HitReactKnockbackTimeRemaining);
    HitReactKnockbackTimeRemaining -= StepTime;

    /* 루트 모션은 메시 기준이라 월드 이동을 바꿔서 더한다. KnockbackScale은 이미 곱해져 있어 이 이동에는 걸리지 않는다 */
    FTransform RootMotion = RootMotionParams.GetRootMotionTransform();
    RootMotion.AddToTranslation(CharacterOwner->GetMesh()->GetComponentTransform().InverseTransformVector(HitReactKnockbackVelocity * StepTime));
    RootMotionParams.Set(RootMotion);
}

void UROPCharacterMovementComponent::HandleImpact(const FHitResult& Hit, float TimeSlice, const FVector& MoveDelta)
{
    Super::HandleImpact(Hit, TimeSlice, MoveDelta);

    /* 재실행은 지난 이동이다. 지금 날아가는 것과 섞이지 않게 한다 */
    if (WireFlySourceID != 0 && CharacterOwner && !CharacterOwner->bClientUpdating)
    {
        bWireFlyBlocked = true;
    }
}

FVector UROPCharacterMovementComponent::ComputeSlideVector(const FVector& Delta, const float Time, const FVector& Normal, const FHitResult& Hit) const
{
    /* 입력 플래그는 이동 기록에 실려 서버, 클라이언트, 재실행이 같은 결과를 낸다 */
    if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireFly))
    {
        return FVector::ZeroVector;
    }

    return Super::ComputeSlideVector(Delta, Time, Normal, Hit);
}

void UROPCharacterMovementComponent::PhysicsRotation(float DeltaTime)
{
    /* 행동 불능(기절·사망)·이동 정지(상호작용 등) : 컨트롤러 방향·이동 방향·잠금 대상 어느 쪽으로도 돌지 않는다.
       (몽타주 루트 모션의 회전은 여기가 아니라 루트 모션 처리에서 적용된다) */
    if (IsIncapacitated() || IsImmobile())
    {
        return;
    }

    Super::PhysicsRotation(DeltaTime);
}

void UROPCharacterMovementComponent::OnMovementInputTagChanged(const FGameplayTag Tag, int32 NewCount)
{
    /* Tag는 등록한 태그 그대로 온다. (하위 태그가 붙어도 등록한 상위 태그로 호출된다) */
    for (const FMovementInputTagBinding& Binding : MovementInputTagBindings)
    {
        if (Binding.Tag == Tag)
        {
            /* 같은 플래그를 켜는 다른 태그가 남아 있으면 켜 둔다 (예 : 기절 → 사망으로 넘어갈 때 State.Downed가 빠져도 State.Dead) */
            SetMovementInputFlag(Binding.InputFlag, NewCount > 0 || HasAnyTagForInputFlag(Binding.InputFlag));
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

void UROPCharacterMovementComponent::OnClientCorrectionReceived(FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection)
{
    /* 임시 측정용 (ROP.Debug.ComboNet) */
    if (UpdatedComponent && ROPComboNetDebug::IsEnabled())
    {
        const FVector ClientLoc = UpdatedComponent->GetComponentLocation();
        const FSavedMove_Character* AckedMove = ClientData.LastAckedMove.Get();

        UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | Correction ackT=%.3f serverLoc=(%.0f,%.0f) ackedClientLoc=(%.0f,%.0f) ackedYaw=%.1f ackedMontage=%s ackedPos=%.3f | now loc=(%.0f,%.0f) yaw=%.1f"),
            *ROPComboNetDebug::Describe(CharacterOwner), TimeStamp, NewLocation.X, NewLocation.Y,
            AckedMove ? AckedMove->SavedLocation.X : 0.f, AckedMove ? AckedMove->SavedLocation.Y : 0.f,
            AckedMove ? AckedMove->SavedRotation.Yaw : 0.f,
            AckedMove ? *GetNameSafe(AckedMove->RootMotionMontage.Get()) : TEXT("?"),
            AckedMove ? AckedMove->RootMotionTrackPosition : -1.f,
            ClientLoc.X, ClientLoc.Y, UpdatedComponent->GetComponentRotation().Yaw);
    }

    Super::OnClientCorrectionReceived(ClientData, TimeStamp, NewLocation, NewVelocity, NewMovementBaseInterfaceData, NewBaseBoneName, bHasBase, bBaseRelativePosition, ServerMovementMode, ServerGravityDirection);
}

/* 1 = 공격 / 회피 중 한도 안에서 클라이언트 위치를 받아들인다 (AttackClientPositionTolerance). 0 = 끔 (비교 시험용) */
static TAutoConsoleVariable<int32> CVarROPNetAttackClientPosition(
    TEXT("ROP.Net.AttackClientPosition"), 1,
    TEXT("1 = while attacking, the server accepts the client's position within a tolerance and budget, 0 = always correct"));

bool UROPCharacterMovementComponent::ServerExceedsAllowablePositionError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode)
{
    PendingAcceptedClientError = -1.f;
    PendingAcceptedKnockback = 0.f;

    /* 누적은 시간이 지나면 줄어든다 */
    AttackClientPositionAccumulated = FMath::Max(0.f, AttackClientPositionAccumulated - AttackClientPositionBudgetRecoverRate * DeltaTime);

    /* 서버가 먼저 시작하는 동작(기절, 일어나기) : 태그가 붙어 있던 마지막 시각을 기억한다 (태그가 빠진 뒤의 유예에 쓴다) */
    const UWorld* World = GetWorld();
    const double Now = World ? World->GetTimeSeconds() : 0.0;

    /* 피격도 서버가 먼저 몽타주(루트 모션)를 시작한다 (UROPGA_HitReact, ServerInitiated) */
    const bool bHitReactMotion = HasOwnerGameplayTag(ROPGameplayTags::State_Reaction_Hit);

    /* 보스방 입장도 서버가 먼저 몽타주(통과 = 루트 모션)를 시작한다 (UROPGA_BossEntryWalk, ServerInitiated) */
    const bool bBossEntryMotion = HasOwnerGameplayTag(ROPGameplayTags::State_Reaction_BossEntry);

    /* 맵 이동 연출도 서버가 먼저 이동을 멈추고 몽타주를 시작한다 (UROPGA_TravelMotionBase, ServerInitiated) */
    const bool bTravelMotion = HasOwnerGameplayTag(ROPGameplayTags::State_Reaction_Travel);

    const bool bServerDrivenMotion = HasOwnerGameplayTag(ROPGameplayTags::State_Downed) || HasOwnerGameplayTag(ROPGameplayTags::State_Reaction_GettingUp) || bHitReactMotion || bBossEntryMotion || bTravelMotion;
    if (bServerDrivenMotion)
    {
        LastServerDrivenMotionTime = Now;
    }

    if (EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::WireFly))
    {
        LastServerWireFlyTime = Now;
    }

    const bool bExceeds = Super::ServerExceedsAllowablePositionError(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation, ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
    if (!bExceeds)
    {
        return false;
    }

    /* 기능이 꺼져 있으면 평소대로 */
    if (AttackClientPositionTolerance <= 0.f || CVarROPNetAttackClientPosition.GetValueOnGameThread() == 0 || !UpdatedComponent)
    {
        return true;
    }

    /* 공격과 회피 : 둘 다 루트 모션으로 몬스터 캡슐에 밀고 들어갈 수 있다.
       착지 동작 : 이동 계산 도중에 시작하는 몽타주라 클라이언트가 한 틱 앞서고(강착지 루트 모션 약 10 cm),
       이동 허용으로 끝낼 때 서버가 구간이 열리기를 기다리는 한두 이동 동안 클라이언트만 걷는다 */
    /* 서버가 Move Cancel을 기다렸다 끝낸 직후 (OnMoveAutonomous_MoveCancel) */
    const bool bAfterDelayedMoveCancel = World && MoveCancelLeniencyEndTime >= 0.0 && Now <= MoveCancelLeniencyEndTime;

    /* 기절 / 일어나기 : 서버가 먼저 몽타주(루트 모션)를 시작하고 클라이언트는 그 통보가 올 때까지 하던 동작을 계속한다.
       통보가 온 뒤에도 클라이언트의 몽타주는 지연만큼 늦게 시작해 지연만큼 늦게 끝나므로, 그동안 이동마다 위치가 어긋난다
       (2026-12-20 지연 200ms : 낙하 기절 0.7초 동안 15 ~ 53 cm 보정 45번, 일어나기 1초 동안 10 ~ 20 cm 보정 54번).
       쓰러져 있거나 일어나는 동안은 조작할 수 없으므로 한도 안에서 클라이언트 위치를 따른다.
       서버에서 태그가 빠진 뒤에도 클라이언트의 몽타주가 끝날 때까지(ServerDrivenMotionLeniencyTailTime) 이어 간다 */
    const bool bServerDrivenMotionLeniency = bServerDrivenMotion
        || (World && LastServerDrivenMotionTime >= 0.0 && Now - LastServerDrivenMotionTime <= ServerDrivenMotionLeniencyTailTime);

    /* 밀리는 중인 원격 플레이어 (SetHitReactKnockback).
       클라이언트가 피격 동작을 시작한 이동부터 쓴다. 그 전에 걸은 거리가 섞이면 밀림 끝에서 한도가 모자란다 */
    const bool bClientReacting = EnumHasAnyFlags(MovementInputFlags, EROPMovementInputFlags::Reaction);
    const float KnockbackAllowance = (bClientReacting && Now <= KnockbackPositionAllowanceEndTime) ? KnockbackPositionAllowance : 0.f;

    if (!bAfterDelayedMoveCancel
        && KnockbackAllowance <= 0.f
        && !bServerDrivenMotionLeniency
        && !HasOwnerGameplayTag(ROPGameplayTags::State_UseAbility_Attack)
        && !HasOwnerGameplayTag(ROPGameplayTags::State_UseAbility_Dodge)
        && !HasOwnerGameplayTag(ROPGameplayTags::State_UseAbility_FableArt)
        && !HasOwnerGameplayTag(ROPGameplayTags::State_Reaction_Landing))
    {
        return true;
    }

    /* 이동 모드가 다른 것(낙하 등)은 위치 차이가 아니므로 평소대로 보정한다.
       줄에 끌려 날아가 바닥에 닿는 이동만 예외 : 도착점이 바닥 높이라 한쪽은 내려섰고 한쪽은 아직 공중일 수 있다.
       날아가기가 끝난 다음 이동까지 이어질 수 있다. 같은 자리면(높이 2 cm 차이) 클라이언트를 따른다 */
    if (PackNetworkMovementMode() != ClientMovementMode)
    {
        TEnumAsByte<EMovementMode> ClientMode(MOVE_None);
        TEnumAsByte<EMovementMode> ClientGroundMode(MOVE_None);
        uint8 ClientCustomMode = 0;
        UnpackNetworkMovementMode(ClientMovementMode, ClientMode, ClientCustomMode, ClientGroundMode);

        const bool bLandingMove = (IsMovingOnGround() && ClientMode == MOVE_Falling) || (IsFalling() && ClientMode == MOVE_Walking);
        constexpr float LandingTolerance = 5.f;
        constexpr double LandingGraceTime = 0.2;
        const bool bWireFlyLanding = LastServerWireFlyTime >= 0.0 && Now - LastServerWireFlyTime <= LandingGraceTime;

        /* 밀려서 턱 밖으로 나간 이동 : 서버는 밀지 않으므로 아직 바닥에 있다 */
        const bool bKnockedOffLedge = KnockbackAllowance > 0.f && IsMovingOnGround() && ClientMode == MOVE_Falling;

        if (!bKnockedOffLedge && (!bLandingMove || !bWireFlyLanding
            || FVector::Dist(UpdatedComponent->GetComponentLocation(), ClientWorldLocation) > LandingTolerance))
        {
            return true;
        }

        if (ROPComboNetDebug::IsEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | WireFly landing accepted"), *ROPComboNetDebug::Describe(CharacterOwner));
        }
    }

    /* 한 번 허용 거리와 누적 상한 안일 때만 받아들인다 */
    const float Tolerance = bHitReactMotion ? FMath::Max(AttackClientPositionTolerance, HitReactClientPositionTolerance) : AttackClientPositionTolerance;
    const float Error = FVector::Dist(UpdatedComponent->GetComponentLocation(), ClientWorldLocation);

    /* 밀린 거리는 따로 받아들이고, 나머지만 평소 한도로 본다 */
    const float KnockbackError = FMath::Min(Error, KnockbackAllowance);
    const float RemainingError = Error - KnockbackError;
    if (RemainingError > Tolerance || AttackClientPositionAccumulated + RemainingError > AttackClientPositionBudget)
    {
        if (ROPComboNetDebug::IsEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | AttackLeniency REFUSED error=%.1f accumulated=%.1f"),
                *ROPComboNetDebug::Describe(CharacterOwner), Error, AttackClientPositionAccumulated);
        }

        return true;
    }

    /* 오류로 보지 않는다. 이어서 호출되는 ServerShouldUseAuthoritativePosition에서 클라이언트 위치를 채택한다 */
    PendingAcceptedClientError = RemainingError;
    PendingAcceptedKnockback = KnockbackError;
    bNetworkLargeClientCorrection = false;

    return false;
}

bool UROPCharacterMovementComponent::ServerShouldUseAuthoritativePosition(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode)
{
    if (PendingAcceptedClientError >= 0.f)
    {
        AttackClientPositionAccumulated += PendingAcceptedClientError;
        KnockbackPositionAllowance = FMath::Max(0.f, KnockbackPositionAllowance - PendingAcceptedKnockback);

        if (ROPComboNetDebug::IsEnabled())
        {
            UE_LOG(LogROPAbility, Log, TEXT("ComboNet %s | AttackLeniency accepted error=%.1f accumulated=%.1f"),
                *ROPComboNetDebug::Describe(CharacterOwner), PendingAcceptedClientError, AttackClientPositionAccumulated);
        }

        PendingAcceptedClientError = -1.f;
        return true;
    }

    return Super::ServerShouldUseAuthoritativePosition(ClientTimeStamp, DeltaTime, Accel, ClientWorldLocation, RelativeClientLocation, ClientMovementBaseInterfaceData, ClientBaseBoneName, ClientMovementMode);
}
