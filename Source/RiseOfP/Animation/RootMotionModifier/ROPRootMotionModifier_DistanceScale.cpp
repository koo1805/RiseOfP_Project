// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPRootMotionModifier_DistanceScale.h"

#include <MotionWarpingComponent.h>
#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimSequenceBase.h>

#include "GlobalDefines/ROPLogDefines.h"

// 거리 배율 디버그 : 1 = 구간이 끝날 때 간 거리와 대상까지의 거리를 로그로 남긴다
static TAutoConsoleVariable<int32> CVarROPDistanceScaleDebug(
    TEXT("ROP.Debug.DistanceScale"), 0,
    TEXT("1 = log the movement and the distance to the target when each DistanceScale window ends"));

UROPRootMotionModifier_DistanceScale::UROPRootMotionModifier_DistanceScale(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
}

void UROPRootMotionModifier_DistanceScale::OnStateChanged(ERootMotionModifierState LastState)
{
    Super::OnStateChanged(LastState);

    const bool bWindowEnded = LastState == ERootMotionModifierState::Active && GetState() != ERootMotionModifierState::Active;
    if (bWindowEnded && CVarROPDistanceScaleDebug.GetValueOnGameThread() > 0)
    {
        LogWindowResult();
    }
}

FTransform UROPRootMotionModifier_DistanceScale::ProcessRootMotion(const FTransform& InRootMotion, float DeltaSeconds)
{
    const float Scale = CalcScale();

    // 높이(Z)는 그대로 둔다. 뛰어오르는 동작의 높이까지 줄이면 착지가 맞지 않는다
    FVector Translation = InRootMotion.GetTranslation();
    Translation.X *= Scale;
    Translation.Y *= Scale;

    FTransform FinalRootMotion = InRootMotion;
    FinalRootMotion.SetTranslation(Translation);
    return FinalRootMotion;
}

bool UROPRootMotionModifier_DistanceScale::CalcVectorToTarget(FVector& OutToTarget) const
{
    const AActor* OwnerActor = GetActorOwner();
    const UMotionWarpingComponent* WarpingComponent = GetOwnerComponent();
    const FMotionWarpingTarget* WarpTarget = WarpingComponent ? WarpingComponent->FindWarpTarget(WarpTargetName) : nullptr;
    if (!OwnerActor || !WarpTarget)
    {
        return false;
    }

    OutToTarget = WarpTarget->GetLocation() - OwnerActor->GetActorLocation();
    OutToTarget.Z = 0.f;
    return true;
}

float UROPRootMotionModifier_DistanceScale::CalcScale() const
{
    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetActorOwner());
    if (!OwnerCharacter || !OwnerCharacter->GetMesh() || !Animation.IsValid())
    {
        return 1.f;
    }

    FVector ToTarget;
    if (!CalcVectorToTarget(ToTarget))
    {
        return 1.f;
    }

    // 지금부터 구간 끝까지 애니메이션이 갈 이동 (메시 컴포넌트 공간 -> 월드, 수평)
    const FTransform RemainingRootMotion = UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Animation.Get(), PreviousPosition, EndTime);
    FVector RemainingMove = OwnerCharacter->GetMesh()->GetComponentTransform().TransformVector(RemainingRootMotion.GetTranslation());
    RemainingMove.Z = 0.f;

    const float RemainingDistance = RemainingMove.Size();
    if (RemainingDistance <= 1.f)
    {
        return 1.f;
    }

    // 가야 할 거리 = 나아가는 방향으로 잰 대상까지의 거리 - 둘 거리.
    // 방향으로 재면 대상을 지나친 뒤에는 음수가 되어, 지나치는 동작(OffsetDistance 음수)도 정한 만큼만 지나간다
    const float DistanceToTarget = FVector::DotProduct(ToTarget, RemainingMove / RemainingDistance);
    const float NeededDistance = DistanceToTarget - OffsetDistance;

    return FMath::Clamp(NeededDistance / RemainingDistance, ScaleMin, FMath::Max(ScaleMin, ScaleMax));
}

void UROPRootMotionModifier_DistanceScale::LogWindowResult() const
{
    const AActor* OwnerActor = GetActorOwner();
    if (!OwnerActor)
    {
        return;
    }

    FVector ToTarget;
    const bool bHasTarget = CalcVectorToTarget(ToTarget);

    // TotalRootMotionWithinWindow : 구간 전체의 애니메이션 이동량 (부모가 기록해 둔다)
    UE_LOG(LogROPAnimation, Log,
        TEXT("[DistanceScale][%s] %s / %s [%.3f ~ %.3f]  Move : Actual %.1f / Anim %.1f  Offset %.1f  Scale [%.2f ~ %.2f]  End Distance : %s"),
        OwnerActor->HasAuthority() ? TEXT("S") : TEXT("C"),
        *OwnerActor->GetName(),
        *GetNameSafe(Animation.Get()),
        StartTime, EndTime,
        FVector::Dist2D(StartTransform.GetLocation(), OwnerActor->GetActorLocation()),
        TotalRootMotionWithinWindow.GetTranslation().Size2D(),
        OffsetDistance, ScaleMin, ScaleMax,
        bHasTarget ? *FString::Printf(TEXT("%.1f"), ToTarget.Size()) : TEXT("no target"));
}
