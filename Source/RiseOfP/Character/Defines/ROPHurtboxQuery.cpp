#include "ROPHurtboxQuery.h"
#include <Character/Components/ROPHurtboxComponent.h>

namespace ROPHurtboxQuery
{
    // 여기 내에서만 사용할 변수 및 함수들 [Static]
    namespace
    {
        // 첫 접촉 시점 이분 탐색 횟수 [2의 16승]
        constexpr int32 TimeSearchIterations = 16;

        // 판정할 수 있는 도형인지
        bool CanUseSegmentShape(const FROPHurtboxWorldShape& Shape)
        {
            return Shape.Type == EROPHurtboxShapeType::Sphere || Shape.Type == EROPHurtboxShapeType::Capsule;
        }

        // 점에서 Hurtbox 축 선분까지의 거리 (Sphere는 점 사이의 거리)
        float DistToShapeAxis(const FVector& Point, const FROPHurtboxWorldShape& Shape)
        {
            return FMath::PointDistToSegment(Point, Shape.PointA, Shape.PointB);
        }

        // 접촉 정보 설정하기
        void SetHitInfo(
            const FVector& AttackPoint, const FVector& ShapePoint,
            float AttackRadius,
            const FROPHurtboxWorldShape& Shape,
            float Time,
            const FVector& DirectionToAttack,
            FROPHurtboxQueryHit& OutHit)
        {
            const FVector Delta = AttackPoint - ShapePoint;
            const float AxisDist = Delta.Size();

            // 두 축이 겹쳐 방향을 정할 수 없으면 대체 방향 (공격이 들어온 반대 방향)
            FVector Direction = AxisDist > UE_KINDA_SMALL_NUMBER ? Delta / AxisDist : DirectionToAttack.GetSafeNormal();
            if (Direction.IsNearlyZero())
            {
                Direction = FVector::UpVector;
            }

            OutHit.BoneName = Shape.BoneName;
            OutHit.SweepTime = Time;
            OutHit.DirectionToAttack = Direction;
            OutHit.ImpactPoint = ShapePoint + Direction * Shape.Radius;
            OutHit.AttackCenter = AttackPoint;
            OutHit.PenetrationDepth = FMath::Max(0.0f, AttackRadius + Shape.Radius - AxisDist);
        }

        // 후보가 지금 선택한 것보다 먼저 접촉했는지
        bool IsEarlierHit(const FROPHurtboxQueryHit& Candidate, const FROPHurtboxQueryHit& Best)
        {
            if (false == FMath::IsNearlyEqual(Candidate.SweepTime, Best.SweepTime))
            {
                return Candidate.SweepTime < Best.SweepTime;
            }

            return Candidate.PenetrationDepth > Best.PenetrationDepth;
        }
    }

    bool SweepSphereToShape(const FVector& Start, const FVector& End, float Radius, const FROPHurtboxWorldShape& Shape, FROPHurtboxQueryHit& OutHit)
    {
        // 예외 처리
        if (false == CanUseSegmentShape(Shape))
        {
            return false;
        }

        const FVector Sweep = End - Start;
        const float SweepLength = Sweep.Size();

        // 움직이지 않았으면 겹침 판정
        if (SweepLength <= UE_KINDA_SMALL_NUMBER)
        {
            return OverlapCapsuleToShape(Start, Start, Radius, Shape, OutHit);
        }

        const float RadiusSum = Radius + Shape.Radius;

        // 1. Sweep 선분과 Hurtbox 선분의 최단 거리로 접촉하는지만 먼저 봄
        FVector ClosestOnSweep;
        FVector ClosestOnShape;
        FMath::SegmentDistToSegmentSafe(Start, End, Shape.PointA, Shape.PointB, ClosestOnSweep, ClosestOnShape);

        if (FVector::DistSquared(ClosestOnSweep, ClosestOnShape) > FMath::Square(RadiusSum))
        {
            return false;
        }

        // 2. 처음 닿은 시점
        float HitTime = 0.0f;
        if (DistToShapeAxis(Start, Shape) > RadiusSum)
        {
            float Low = 0.0f;
            float High = FVector::Dist(Start, ClosestOnSweep) / SweepLength;

            for (int32 Iteration = 0; Iteration < TimeSearchIterations; ++Iteration)
            {
                const float Middle = (Low + High) * 0.5f;
                if (DistToShapeAxis(Start + Sweep * Middle, Shape) <= RadiusSum)
                {
                    High = Middle;
                }
                else
                {
                    Low = Middle;
                }
            }

            // High는 항상 닿아 있는 쪽
            HitTime = High;
        }

        // 3. 닿은 순간의 공격 구 중심과 Hurtbox 축 위의 가장 가까운 점
        const FVector AttackPoint = Start + Sweep * HitTime;
        const FVector ShapePoint = FMath::ClosestPointOnSegment(AttackPoint, Shape.PointA, Shape.PointB);

        // 축이 겹치면 공격이 들어온 반대 방향을 사용
        SetHitInfo(AttackPoint, ShapePoint, Radius, Shape, HitTime, -Sweep, OutHit);

        return true;
    }

    bool SweepSphereToShapes(const FVector& Start, const FVector& End, float Radius, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit)
    {
        bool bAnyHit = false;
        FROPHurtboxQueryHit Candidate;

        for (int32 Index = 0; Index < Shapes.Num(); ++Index)
        {
            if (false == SweepSphereToShape(Start, End, Radius, Shapes[Index], Candidate))
            {
                continue;
            }

            Candidate.ShapeIndex = Index;
            if (false == bAnyHit || IsEarlierHit(Candidate, OutHit))
            {
                OutHit = Candidate;
                bAnyHit = true;
            }
        }

        return bAnyHit;
    }

    bool OverlapSphereToShapes(const FVector& Center, float Radius, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit)
    {
        return OverlapCapsuleToShapes(Center, Center, Radius, Shapes, OutHit);
    }

    bool OverlapCapsuleToShape(const FVector& PointA, const FVector& PointB, float Radius, const FROPHurtboxWorldShape& Shape, FROPHurtboxQueryHit& OutHit)
    {
        // 예외 처리
        if (false == CanUseSegmentShape(Shape))
        {
            return false;
        }

        // 두 선분의 가장 가까운 점
        FVector AttackPoint;
        FVector ShapePoint;
        FMath::SegmentDistToSegmentSafe(PointA, PointB, Shape.PointA, Shape.PointB, AttackPoint, ShapePoint);

        const float RadiusSum = Radius + Shape.Radius;
        if (FVector::DistSquared(AttackPoint, ShapePoint) > FMath::Square(RadiusSum))
        {
            return false;
        }

        SetHitInfo(AttackPoint, ShapePoint, Radius, Shape, 0.0f, FVector::UpVector, OutHit);

        return true;
    }

    bool OverlapCapsuleToShapes(const FVector& PointA, const FVector& PointB, float Radius, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit)
    {
        bool bAnyHit = false;
        FROPHurtboxQueryHit Candidate;

        for (int32 Index = 0; Index < Shapes.Num(); ++Index)
        {
            if (false == OverlapCapsuleToShape(PointA, PointB, Radius, Shapes[Index], Candidate))
            {
                continue;
            }

            Candidate.ShapeIndex = Index;
            if (false == bAnyHit || Candidate.PenetrationDepth > OutHit.PenetrationDepth)
            {
                OutHit = Candidate;
                bAnyHit = true;
            }
        }

        return bAnyHit;
    }
}