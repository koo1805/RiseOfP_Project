#include "ROPHurtboxQuery.h"
#include <Character/Components/ROPHurtboxComponent.h>

namespace ROPHurtboxQuery
{
    // 여기 내에서만 사용할 변수 및 함수들 [Static]
    namespace
    {
        // 첫 접촉 시점 이분 탐색 횟수 [2의 16승]
        constexpr int32 TimeSearchIterations = 16;

        // Box 최단 거리 탐색 횟수
        constexpr int32 BoxSearchIterations = 20;

        // 황금비의 역수
        constexpr float InvGoldenRatio = 0.6180339887f;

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

        // Box 로컬 공간의 점 -> Box 위에서 가장 가까운 점 (Box 안이면 그 점 그대로)
        FVector ClosestPointOnLocalBox(const FVector& LocalPoint, const FVector& HalfExtent)
        {
            return FVector(
                FMath::Clamp(LocalPoint.X, -HalfExtent.X, HalfExtent.X),
                FMath::Clamp(LocalPoint.Y, -HalfExtent.Y, HalfExtent.Y),
                FMath::Clamp(LocalPoint.Z, -HalfExtent.Z, HalfExtent.Z));
        }

        // Box 로컬 공간의 점과 Box 사이의 거리 제곱 (Box 안이면 0)
        float DistSquaredToLocalBox(const FVector& LocalPoint, const FVector& HalfExtent)
        {
            return FVector::DistSquared(LocalPoint, ClosestPointOnLocalBox(LocalPoint, HalfExtent));
        }

        // 선분(LocalA -> LocalB)에서 Box와 가장 가까운 점의 진행률 [0, 1]
        // 선분 위 점과 Box 사이의 거리는 볼록 함수 -> 황금 분할 탐색으로 최소 지점을 찾음
        float FindClosestTimeToLocalBox(const FVector& LocalA, const FVector& LocalB, const FVector& HalfExtent)
        {
            const FVector Segment = LocalB - LocalA;

            // Sphere(길이 0)는 탐색할 필요 없음
            if (Segment.IsNearlyZero())
            {
                return 0.0f;
            }

            float Low = 0.0f;
            float High = 1.0f;
            float Left = High - (High - Low) * InvGoldenRatio;
            float Right = Low + (High - Low) * InvGoldenRatio;
            float LeftDist = DistSquaredToLocalBox(LocalA + Segment * Left, HalfExtent);
            float RightDist = DistSquaredToLocalBox(LocalA + Segment * Right, HalfExtent);

            for (int32 Iteration = 0; Iteration < BoxSearchIterations; ++Iteration)
            {
                // 더 가까운 쪽을 남기고 구간을 줄임 (이전 계산 하나는 재사용)
                if (LeftDist <= RightDist)
                {
                    High = Right;
                    Right = Left;
                    RightDist = LeftDist;
                    Left = High - (High - Low) * InvGoldenRatio;
                    LeftDist = DistSquaredToLocalBox(LocalA + Segment * Left, HalfExtent);
                }
                else
                {
                    Low = Left;
                    Left = Right;
                    LeftDist = RightDist;
                    Right = Low + (High - Low) * InvGoldenRatio;
                    RightDist = DistSquaredToLocalBox(LocalA + Segment * Right, HalfExtent);
                }
            }

            return (Low + High) * 0.5f;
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

    bool OverlapBoxToShape(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent, const FROPHurtboxWorldShape& Shape, FROPHurtboxQueryHit& OutHit)
    {
        // 예외 처리
        if (false == CanUseSegmentShape(Shape))
        {
            return false;
        }

        // 음수 크기가 들어와도 같은 Box로 처리
        const FVector Extent = HalfExtent.GetAbs();

        // 1. Box를 감싸는 구로 먼저 걸러냄 (멀리 있는 도형은 탐색하지 않음)
        const float BoundRadius = Extent.Size() + Shape.Radius;
        if (FMath::PointDistToSegmentSquared(Center, Shape.PointA, Shape.PointB) > FMath::Square(BoundRadius))
        {
            return false;
        }

        // 2. Hurtbox 축을 Box 로컬 공간으로 옮김
        const FVector LocalA = Rotation.UnrotateVector(Shape.PointA - Center);
        const FVector LocalB = Rotation.UnrotateVector(Shape.PointB - Center);

        // 3. 축 위에서 Box와 가장 가까운 점과, Box 위에서 그 점과 가장 가까운 점
        const float ClosestTime = FindClosestTimeToLocalBox(LocalA, LocalB, Extent);
        const FVector LocalShapePoint = FMath::Lerp(LocalA, LocalB, ClosestTime);
        const FVector LocalBoxPoint = ClosestPointOnLocalBox(LocalShapePoint, Extent);

        if (FVector::DistSquared(LocalShapePoint, LocalBoxPoint) > FMath::Square(Shape.Radius))
        {
            return false;
        }

        // 4. 월드 공간으로 되돌림
        const FVector ShapePoint = FMath::Lerp(Shape.PointA, Shape.PointB, ClosestTime);
        const FVector BoxPoint = Center + Rotation.RotateVector(LocalBoxPoint);

        // Box 위의 점을 반지름 0인 공격 구로 보고 기존 접촉 정보 설정을 그대로 사용
        // 축이 Box 안에 들어와 방향을 정할 수 없으면 Box 중심 쪽 방향을 사용
        SetHitInfo(BoxPoint, ShapePoint, 0.0f, Shape, 0.0f, Center - ShapePoint, OutHit);

        return true;
    }

    bool OverlapBoxToShapes(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit)
    {
        bool bAnyHit = false;
        FROPHurtboxQueryHit Candidate;

        for (int32 Index = 0; Index < Shapes.Num(); ++Index)
        {
            if (false == OverlapBoxToShape(Center, Rotation, HalfExtent, Shapes[Index], Candidate))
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