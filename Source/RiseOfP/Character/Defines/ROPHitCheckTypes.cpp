#include "ROPHitCheckTypes.h"
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Defines/ROPHurtboxQuery.h>
#include <Components/SkeletalMeshComponent.h>
#include <DrawDebugHelpers.h>

bool FROPHitCheckShapeInfo::BuildWorldShape(const USkeletalMeshComponent* MeshComp, FROPHitCheckWorldShape& OutShape) const
{
    // 예외 처리
    if (nullptr == MeshComp)
    {
        return false;
    }

    // 1. 기준 트랜스폼 (소켓이 없으면 메시 컴포넌트)
    FTransform BaseTransform;
    if (SocketName.IsNone())
    {
        BaseTransform = MeshComp->GetComponentTransform();
    }
    else
    {
        if (false == MeshComp->DoesSocketExist(SocketName))
        {
            return false;
        }

        BaseTransform = MeshComp->GetSocketTransform(SocketName, RTS_World);
    }

    // 메시 스케일은 반영하지 않음 (원작 수치를 cm 그대로 사용)
    BaseTransform.SetScale3D(FVector::OneVector);

    // 2. 오프셋 적용
    const FTransform WorldTransform = FTransform(OffsetRotation, OffsetLocation) * BaseTransform;

    OutShape.ShapeType = ShapeType;
    OutShape.Center = WorldTransform.GetLocation();
    OutShape.Rotation = WorldTransform.GetRotation();
    OutShape.PointA = OutShape.Center;
    OutShape.PointB = OutShape.Center;
    OutShape.Radius = 0.0f;
    OutShape.BoxHalfExtent = FVector::ZeroVector;

    // 3. 도형별 값
    switch (ShapeType)
    {
    case EROPHitCheckShapeType::Sphere:
    {
        OutShape.Radius = FMath::Max(0.0f, SphereRadius);
        break;
    }

    case EROPHitCheckShapeType::Capsule:
    {
        // CapsuleLength = 반지름 포함 전체 길이 -> 반높이 CapsuleLength / 2 | 선분 반길이 = 반높이 - 반지름
        OutShape.Radius = FMath::Max(0.0f, CapsuleRadius);
        const float HalfHeight = FMath::Max(CapsuleLength * 0.5f, OutShape.Radius);
        const float SegmentHalfLength = HalfHeight - OutShape.Radius;
        const FVector Axis = OutShape.Rotation.GetAxisZ();

        OutShape.PointA = OutShape.Center - Axis * SegmentHalfLength;
        OutShape.PointB = OutShape.Center + Axis * SegmentHalfLength;
        break;
    }

    case EROPHitCheckShapeType::Box:
    default:
    {
        OutShape.BoxHalfExtent = BoxHalfExtent.GetAbs();
        break;
    }
    }

    return true;
}

namespace ROPHitCheck
{
    // 여기 안에서만 사용할 함수
    namespace
    {
        // Capsule Sweep 때 축 위에 둘 점 개수 범위 (점 사이 간격 <= 반지름)
        constexpr int32 MinCapsuleSweepSamples = 2;
        constexpr int32 MaxCapsuleSweepSamples = 16;

        // 후보가 지금 선택한 것보다 먼저 접촉했는지 (같은 시점이면 더 깊이 겹친 쪽)
        bool IsEarlierHit(const FROPHurtboxQueryHit& Candidate, const FROPHurtboxQueryHit& Best)
        {
            if (false == FMath::IsNearlyEqual(Candidate.SweepTime, Best.SweepTime))
            {
                return Candidate.SweepTime < Best.SweepTime;
            }

            return Candidate.PenetrationDepth > Best.PenetrationDepth;
        }

        // Capsule 축 위 점들을 이전 위치->지금 위치로 구 스윕
        bool SweepCapsule(const FROPHitCheckWorldShape& Prev, const FROPHitCheckWorldShape& Current,
            const TArray<FROPHurtboxWorldShape>&HurtboxShapes, FROPHurtboxQueryHit& OutHit)
        {
            const float SegmentLength = FMath::Max(FVector::Dist(Current.PointA, Current.PointB), FVector::Dist(Prev.PointA, Prev.PointB));
            const float Spacing = FMath::Max(Current.Radius, 1.0f);
            const int32 NumSamples = FMath::Clamp(FMath::CeilToInt(SegmentLength / Spacing) + 1, MinCapsuleSweepSamples, MaxCapsuleSweepSamples);

            bool bAnyHit = false;
            FROPHurtboxQueryHit Candidate;

            for (int32 Index = 0; Index < NumSamples; ++Index)
            {
                const float Alpha = static_cast<float>(Index) / static_cast<float>(NumSamples - 1);
                const FVector Start = FMath::Lerp(Prev.PointA, Prev.PointB, Alpha);
                const FVector End = FMath::Lerp(Current.PointA, Current.PointB, Alpha);

                if (false == ROPHurtboxQuery::SweepSphereToShapes(Start, End, Current.Radius, HurtboxShapes, Candidate))
                {
                    continue;
                }

                if (false == bAnyHit || IsEarlierHit(Candidate, OutHit))
                {
                    OutHit = Candidate;
                    bAnyHit = true;
                }
            }

            return bAnyHit;
        }
    }

    bool QueryHurtbox(const FROPHitCheckWorldShape& Shape, const FROPHitCheckWorldShape* PrevShape, const TArray<FROPHurtboxWorldShape>& HurtboxShapes, FROPHurtboxQueryHit& OutHit)
    {
        // Sweep은 이전 도형이 같은 종류일 때만
        const bool bSweep = (nullptr != PrevShape) && (PrevShape->ShapeType == Shape.ShapeType);

        switch (Shape.ShapeType)
        {
        case EROPHitCheckShapeType::Sphere:
            if (bSweep)
            {
                return ROPHurtboxQuery::SweepSphereToShapes(PrevShape->Center, Shape.Center, Shape.Radius, HurtboxShapes, OutHit);
            }
            return ROPHurtboxQuery::OverlapSphereToShapes(Shape.Center, Shape.Radius, HurtboxShapes, OutHit);

        case EROPHitCheckShapeType::Capsule:
            if (bSweep)
            {
                return SweepCapsule(*PrevShape, Shape, HurtboxShapes, OutHit);
            }
            return ROPHurtboxQuery::OverlapCapsuleToShapes(Shape.PointA, Shape.PointB, Shape.Radius, HurtboxShapes, OutHit);

        case EROPHitCheckShapeType::Box:
        default:
            return ROPHurtboxQuery::OverlapBoxToShapes(Shape.Center, Shape.Rotation, Shape.BoxHalfExtent, HurtboxShapes, OutHit);
        }
    }

    void DrawShape(const UWorld* World, const FROPHitCheckWorldShape& Shape, const FColor& Color, float Duration)
    {
#if ENABLE_DRAW_DEBUG
        if (nullptr == World)
        {
            return;
        }

        switch (Shape.ShapeType)
        {
        case EROPHitCheckShapeType::Sphere:
            DrawDebugSphere(World, Shape.Center, Shape.Radius, 12, Color, false, Duration);
            break;

        case EROPHitCheckShapeType::Capsule:
        {
            const float HalfHeight = FVector::Dist(Shape.PointA, Shape.PointB) * 0.5f + Shape.Radius;
            DrawDebugCapsule(World, Shape.Center, HalfHeight, Shape.Radius, Shape.Rotation, Color, false, Duration);
            break;
        }

        case EROPHitCheckShapeType::Box:
        default:
            DrawDebugBox(World, Shape.Center, Shape.BoxHalfExtent, Shape.Rotation, Color, false, Duration);
            break;
        }
#endif
    }
}