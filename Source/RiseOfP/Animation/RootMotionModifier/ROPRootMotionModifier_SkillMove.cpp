// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPRootMotionModifier_SkillMove.h"

#include <MotionWarpingComponent.h>
#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimSequenceBase.h>

#include "GlobalDefines/ROPLogDefines.h"

// SkillMove 디버그 : 1 = 구간이 끝날 때 그 구간에서 돈 각도·이동한 거리를 로그로 남긴다
static TAutoConsoleVariable<int32> CVarROPSkillMoveDebug(
    TEXT("ROP.Debug.SkillMove"), 0,
    TEXT("1 = log the rotation / movement of each SkillMove window when it ends"));

UROPRootMotionModifier_SkillMove::UROPRootMotionModifier_SkillMove(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
}

void UROPRootMotionModifier_SkillMove::OnStateChanged(ERootMotionModifierState LastState)
{
    Super::OnStateChanged(LastState);

    // 구간이 끝났을 때 (Active에서 벗어날 때) 한 번 남긴다
    const bool bWindowEnded = LastState == ERootMotionModifierState::Active && GetState() != ERootMotionModifierState::Active;
    if (bWindowEnded && CVarROPSkillMoveDebug.GetValueOnGameThread() > 0)
    {
        LogWindowResult();
    }
}

FTransform UROPRootMotionModifier_SkillMove::ProcessRootMotion(const FTransform& InRootMotion, float DeltaSeconds)
{
    FTransform FinalRootMotion = InRootMotion;

    // 이 프레임의 회전 = 애니메이션 회전(버리면 없음) + 대상 쪽으로 더 돌 양
    FQuat FinalRotation = bIgnoreRootMotionRotation ? FQuat::Identity : InRootMotion.GetRotation();

    float YawToTarget = 0.f;
    if (bRotateTracking && !bTrackingGivenUp && !IsTrackingOverriddenByLaterWindow() && CalcYawToTarget(YawToTarget))
    {
        if (IsTargetOutOfGiveUpRange(YawToTarget))
        {
            // 대상이 포기 각도 밖으로 나갔다. 이 구간에서는 더 추적하지 않는다
            bTrackingGivenUp = true;
        }
        else
        {
            // 루트 모션은 메시 컴포넌트 공간 값이지만, 메시는 캐릭터에 Z축 회전(-90도)으로만 붙어 있어
            // Z축 둘레 회전(Yaw)은 월드에서 잰 각도를 그대로 써도 같다.
            float YawDelta = CalcTrackingYawDelta(YawToTarget, DeltaSeconds);
            YawDelta = ClampYawDeltaByRotateLimit(YawDelta);
            AccumulatedTrackingYaw += YawDelta;

            const FQuat TrackingRotation(FVector::UpVector, FMath::DegreesToRadians(YawDelta));

            FinalRotation = TrackingRotation * FinalRotation;
        }
    }

    if (bRotateFixedAngle)
    {
        const float FixedYawDelta = CalcFixedYawDelta();
        AccumulatedFixedYaw += FixedYawDelta;

        const FQuat FixedRotation(FVector::UpVector, FMath::DegreesToRadians(FixedYawDelta));

        FinalRotation = FixedRotation * FinalRotation;
    }

    FinalRootMotion.SetRotation(FinalRotation);

    // 이 프레임의 이동 = 애니메이션 이동(버리면 없음) + 더 갈 양 (대상 쪽 이동이 켜져 있으면 그쪽, 아니면 바라보는 방향)
    FVector FinalTranslation = bIgnoreRootMotionMove ? FVector::ZeroVector : InRootMotion.GetTranslation();

    const AActor* OwnerActor = GetActorOwner();
    if (bMoveToTarget)
    {
        const FVector MoveDelta = CalcMoveToTargetDelta(DeltaSeconds);
        AccumulatedAddedMove += MoveDelta.Size();

        FinalTranslation += ConvertWorldToRootMotionSpace(MoveDelta);
    }
    else if (bMoveForward && OwnerActor)
    {
        const float MoveDelta = CalcForwardMoveDistance(DeltaSeconds);
        AccumulatedAddedMove += MoveDelta;

        FinalTranslation += ConvertWorldToRootMotionSpace(OwnerActor->GetActorForwardVector() * MoveDelta);
    }

    FinalRootMotion.SetTranslation(FinalTranslation);

    return FinalRootMotion;
}

bool UROPRootMotionModifier_SkillMove::FindTargetLocation(FVector& OutLocation) const
{
    const UMotionWarpingComponent* WarpingComponent = GetOwnerComponent();
    if (!WarpingComponent)
    {
        return false;
    }

    const FMotionWarpingTarget* WarpTarget = WarpingComponent->FindWarpTarget(WarpTargetName);
    if (!WarpTarget)
    {
        return false;
    }

    OutLocation = WarpTarget->GetLocation();
    return true;
}

bool UROPRootMotionModifier_SkillMove::CalcYawToTarget(float& OutYawToTarget) const
{
    const AActor* OwnerActor = GetActorOwner();
    if (!OwnerActor)
    {
        return false;
    }

    FVector TargetLocation;
    if (!FindTargetLocation(TargetLocation))
    {
        return false;
    }

    const FVector ToTarget = (TargetLocation - OwnerActor->GetActorLocation()).GetSafeNormal2D();
    if (ToTarget.IsNearlyZero())
    {
        return false;
    }

    OutYawToTarget = FMath::FindDeltaAngleDegrees(OwnerActor->GetActorRotation().Yaw, ToTarget.Rotation().Yaw);
    return true;
}

bool UROPRootMotionModifier_SkillMove::IsTrackingOverriddenByLaterWindow() const
{
    const UMotionWarpingComponent* WarpingComponent = GetOwnerComponent();
    if (!WarpingComponent)
    {
        return false;
    }

    // 지금 활성인 SkillMove 구간 중 추적을 켠 것이 여럿이면, 가장 늦게 시작한 구간만 추적한다.
    // (원작 이동 구간에는 추적 값이 같이 들어 있어 회전 구간과 겹친다. 둘 다 돌면 속도가 합쳐지고 서로 반대로 돌기도 한다)
    bool bFoundSelf = false;
    for (const URootMotionModifier* Modifier : WarpingComponent->GetModifiers())
    {
        if (Modifier == this)
        {
            bFoundSelf = true;
            continue;
        }

        const UROPRootMotionModifier_SkillMove* Other = Cast<UROPRootMotionModifier_SkillMove>(Modifier);
        if (!Other || Other->GetState() != ERootMotionModifierState::Active || !Other->bRotateTracking)
        {
            continue;
        }

        // 시작 시각이 같으면 목록에서 뒤에 있는 쪽을 나중 구간으로 본다
        const bool bOtherIsLater = Other->StartTime > StartTime || (Other->StartTime == StartTime && bFoundSelf);
        if (bOtherIsLater)
        {
            return true;
        }
    }

    return false;
}

bool UROPRootMotionModifier_SkillMove::IsTargetOutOfGiveUpRange(float YawToTarget) const
{
    // 360 이상이면 포기하지 않는다
    if (RotateTrackingGiveUpDegree >= 360.f)
    {
        return false;
    }

    // 포기 각도는 정면을 가운데로 한 전체 폭이라 좌우로는 절반씩이다
    return FMath::Abs(YawToTarget) > RotateTrackingGiveUpDegree * 0.5f;
}

float UROPRootMotionModifier_SkillMove::CalcTrackingYawDelta(float YawToTarget, float DeltaSeconds) const
{
    // 바라볼 방향 = 대상 방향에서 오프셋만큼 비낀 방향
    // 지금 방향에서 거기까지 남은 각도 (-180 ~ 180)
    const float RemainingYaw = FRotator::NormalizeAxis(YawToTarget + RotateTrackingAngleOffset);

    // 한쪽으로만 돌 수 있으면, 반대쪽으로 돌아야 할 때는 돌지 않는다 (왼쪽 음수 / 오른쪽 양수)
    if (RotateTrackingDirection == EROPSkillMoveTrackingDirection::Left && RemainingYaw > 0.f)
    {
        return 0.f;
    }
    if (RotateTrackingDirection == EROPSkillMoveTrackingDirection::Right && RemainingYaw < 0.f)
    {
        return 0.f;
    }

    // 이 프레임에 돌 수 있는 양만큼만 돈다
    const float MaxStep = RotateTrackingSpeed * DeltaSeconds;
    return FMath::Clamp(RemainingYaw, -MaxStep, MaxStep);
}

float UROPRootMotionModifier_SkillMove::CalcWindowProgress() const
{
    // StartTime / EndTime : 이 구간의 몽타주 안 시작 / 끝 시각
    // PreviousPosition / CurrentPosition : 지난 프레임 / 이번 프레임의 몽타주 재생 위치
    const float Duration = EndTime - StartTime;
    if (Duration <= UE_KINDA_SMALL_NUMBER)
    {
        return 1.f;
    }

    // 재생 위치가 구간 끝을 넘어가는 프레임에는 이 모디파이어가 불리지 않을 수 있다 (엔진이 그 전에 구간을 끝낸다).
    // 그래서 다음 프레임에 끝을 넘을 것 같으면 이번 프레임에 끝까지 간 것으로 본다.
    // 프레임 간격이 일정하지 않으므로 이번 프레임에 재생된 양의 1.5배만큼 여유를 둔다.
    const float FrameStep = FMath::Max(CurrentPosition - PreviousPosition, 0.f);
    if (CurrentPosition + FrameStep * 1.5f >= EndTime)
    {
        return 1.f;
    }

    return FMath::Clamp((CurrentPosition - StartTime) / Duration, 0.f, 1.f);
}

float UROPRootMotionModifier_SkillMove::CalcFixedYawDelta() const
{
    // 지금까지 돌았어야 할 각도에서 이미 돈 각도를 뺀 만큼 돈다.
    // 프레임마다 "이번 프레임 몫"을 더하는 방식은 구간에 걸친 첫 프레임의 몫이 빠져 끝났을 때 각도가 모자랐다.
    return RotateAngle * CalcWindowProgress() - AccumulatedFixedYaw;
}

float UROPRootMotionModifier_SkillMove::CalcForwardMoveDistance(float DeltaSeconds) const
{
    // 거리가 없으면 : 구간 내내 MoveSpeed로 앞으로 간다
    if (FMath::IsNearlyZero(MoveDistance))
    {
        return MoveSpeed * DeltaSeconds;
    }

    // 거리가 있으면 : 그 거리를 구간 전체에 고르게 나눠 간다 (고정 각도 회전과 같은 방식, 음수 거리면 뒤로)
    return MoveDistance * CalcWindowProgress() - AccumulatedAddedMove;
}

FVector UROPRootMotionModifier_SkillMove::CalcMoveToTargetDelta(float DeltaSeconds) const
{
    const AActor* OwnerActor = GetActorOwner();
    if (!OwnerActor)
    {
        return FVector::ZeroVector;
    }

    FVector TargetLocation;
    if (!FindTargetLocation(TargetLocation))
    {
        return FVector::ZeroVector;
    }

    // 대상까지의 수평 방향과 거리
    FVector ToTarget = TargetLocation - OwnerActor->GetActorLocation();
    ToTarget.Z = 0.f;

    const float DistanceToTarget = ToTarget.Size();
    if (DistanceToTarget <= UE_KINDA_SMALL_NUMBER)
    {
        return FVector::ZeroVector;
    }

    // 더 다가갈 수 있는 거리 = 대상까지 거리 - 자기 캡슐 반지름 - 멈출 거리
    const float RemainingDistance = DistanceToTarget - OwnerActor->GetSimpleCollisionRadius() - MoveToTargetOffsetDistance;
    if (RemainingDistance <= 0.f)
    {
        return FVector::ZeroVector;
    }

    // 이 프레임에 갈 수 있는 양만큼만 간다
    const float MoveDelta = FMath::Min(RemainingDistance, MoveToTargetSpeed * DeltaSeconds);
    return ToTarget / DistanceToTarget * MoveDelta;
}

FVector UROPRootMotionModifier_SkillMove::ConvertWorldToRootMotionSpace(const FVector& WorldVector) const
{
    // 루트 모션은 메시 컴포넌트 공간 값이다. 메시는 캐릭터에 -90도 돌아 붙어 있어 캐릭터의 앞이 메시의 +Y다.
    // 엔진이 나중에 메시 트랜스폼으로 월드로 바꾸므로, 여기서는 그 반대로 바꿔 넣는다.
    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetActorOwner());
    if (!OwnerCharacter || !OwnerCharacter->GetMesh())
    {
        return FVector::ZeroVector;
    }

    return OwnerCharacter->GetMesh()->GetComponentTransform().InverseTransformVector(WorldVector);
}

float UROPRootMotionModifier_SkillMove::ClampYawDeltaByRotateLimit(float YawDelta) const
{
    // 0이면 제한 없음
    if (RotateLimit <= 0.f)
    {
        return YawDelta;
    }

    // 이번에 돈 뒤의 누적 각도가 -상한 ~ +상한을 넘지 않게 한다
    const float NewAccumulatedYaw = FMath::Clamp(AccumulatedTrackingYaw + YawDelta, -RotateLimit, RotateLimit);
    return NewAccumulatedYaw - AccumulatedTrackingYaw;
}

void UROPRootMotionModifier_SkillMove::LogWindowResult() const
{
    const AActor* OwnerActor = GetActorOwner();
    if (!OwnerActor)
    {
        return;
    }

    // StartTransform : 구간이 시작될 때의 캐릭터 트랜스폼 (부모가 기록해 둔다)
    // 실제로 돈 각도 / 이동한 거리 = 애니메이션 + 이 모디파이어가 더한 것 + 이동 컴포넌트가 막은 것까지 반영된 결과
    const float ActualYaw = FMath::FindDeltaAngleDegrees(StartTransform.Rotator().Yaw, OwnerActor->GetActorRotation().Yaw);
    const float ActualMove = FVector::Dist2D(StartTransform.GetLocation(), OwnerActor->GetActorLocation());

    float YawToTarget = 0.f;
    const bool bHasTarget = CalcYawToTarget(YawToTarget);

    UE_LOG(LogROPAnimation, Log,
        TEXT("[SkillMove][%s] %s / %s [%.3f ~ %.3f]  Yaw : Actual %.1f (Tracking %.1f, Fixed %.1f, GaveUp %d)  Move : Actual %.1f (Added %.1f)  End YawToTarget : %s"),
        OwnerActor->HasAuthority() ? TEXT("S") : TEXT("C"),
        *OwnerActor->GetName(),
        *GetNameSafe(Animation.Get()),
        StartTime, EndTime,
        ActualYaw, AccumulatedTrackingYaw, AccumulatedFixedYaw, bTrackingGivenUp ? 1 : 0,
        ActualMove, AccumulatedAddedMove,
        bHasTarget ? *FString::Printf(TEXT("%.1f"), YawToTarget) : TEXT("no target"));
}
