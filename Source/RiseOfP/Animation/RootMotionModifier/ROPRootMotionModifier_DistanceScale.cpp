// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPRootMotionModifier_DistanceScale.h"

#include <MotionWarpingComponent.h>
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

    // 배율은 구간이 시작될 때 한 번만 정한다 (구간 전체의 루트 모션 이동량은 부모가 방금 구해 두었다)
    if (GetState() == ERootMotionModifierState::Active)
    {
        Scale = CalcScale();
    }

    const bool bWindowEnded = LastState == ERootMotionModifierState::Active && GetState() != ERootMotionModifierState::Active;
    if (bWindowEnded && CVarROPDistanceScaleDebug.GetValueOnGameThread() > 0)
    {
        LogWindowResult();
    }
}

FTransform UROPRootMotionModifier_DistanceScale::ProcessRootMotion(const FTransform& InRootMotion, float DeltaSeconds)
{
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
    FVector ToTarget;
    if (!CalcVectorToTarget(ToTarget))
    {
        return 1.f;
    }

    // 구간의 이동량과 대상까지의 거리를 방향과 상관없이 길이로 비교한다.
    // 좌우로 꺾으며 다가가는 동작은 옆 이동도 거리에 맞춰 같이 커지고 작아져야 지그재그로 좁혀 온다
    const float WindowDistance = TotalRootMotionWithinWindow.GetTranslation().Size2D();
    if (WindowDistance <= 1.f)
    {
        return 1.f;
    }

    // 가야 할 거리 = 대상까지의 거리 - 둘 거리 (둘 거리가 음수면 그만큼 지나친다)
    const float NeededDistance = ToTarget.Size() - OffsetDistance;

    return FMath::Clamp(NeededDistance / WindowDistance, ScaleMin, FMath::Max(ScaleMin, ScaleMax));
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
        TEXT("[DistanceScale][%s] %s / %s [%.3f ~ %.3f]  Move : Actual %.1f / Anim %.1f  Offset %.1f  Scale %.2f [%.2f ~ %.2f]  End Distance : %s"),
        OwnerActor->HasAuthority() ? TEXT("S") : TEXT("C"),
        *OwnerActor->GetName(),
        *GetNameSafe(Animation.Get()),
        StartTime, EndTime,
        FVector::Dist2D(StartTransform.GetLocation(), OwnerActor->GetActorLocation()),
        TotalRootMotionWithinWindow.GetTranslation().Size2D(),
        OffsetDistance, Scale, ScaleMin, ScaleMax,
        bHasTarget ? *FString::Printf(TEXT("%.1f"), ToTarget.Size()) : TEXT("no target"));
}
