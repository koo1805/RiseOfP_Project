// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCommonFunctionLibrary.h"
#include <Kismet/KismetMathLibrary.h>

bool UROPCommonFunctionLibrary::IntersectPlanes(const FPlane& P1, const FPlane& P2, const FPlane& P3, FVector& OutPoint)
{
    /* 각 평면의 법선벡터 */
    FVector PlaneNormal1(P1.X, P1.Y, P1.Z), PlaneNormal2(P2.X, P2.Y, P2.Z), PlaneNormal3(P3.X, P3.Y, P3.Z);

    /* 세 평면이 교차점을 가지고 있는지 판단 : 두 평면의 법선벡터와 수직인 벡터를 나머지 평면의 법선벡터과 방향 비교 */
    /* 교차점이 있다면, 나머지 법선벡터와 방향이 같거나 반대방향이어야 한다.(수직이면 => 아주 작은값, 교차점 없음) */
    const float denom = FVector::DotProduct(PlaneNormal1, FVector::CrossProduct(PlaneNormal2, PlaneNormal3));
    if (FMath::Abs(denom) < KINDA_SMALL_NUMBER)
    {
        return false;
    }

    /* 각 평면의 법선벡터와 교차하는 선 위에 위치한 점들을 구한뒤 합하여 세 평면의 방향 삼중곱을 나눠 평균을 구한다. */
    OutPoint = ((P1.W * FVector::CrossProduct(PlaneNormal2, PlaneNormal3)) +
        (P2.W * FVector::CrossProduct(PlaneNormal3, PlaneNormal1)) +
        (P3.W * FVector::CrossProduct(PlaneNormal1, PlaneNormal2))) / denom;

    return true;
}

bool UROPCommonFunctionLibrary::GetViewFrustumCorners(const FConvexVolume& ViewFrustum, TArray<FVector>& OutCorners)
{
    // 평면 인덱스 확인 (Near, Left, Right, Top, Bottom, Far)
    if (ViewFrustum.Planes.Num() != eViewFrustumPlanes::PlaneMax)
    {
        return false;
    }

    const FPlane& Near = ViewFrustum.Planes[eViewFrustumPlanes::Near];
    const FPlane& Left = ViewFrustum.Planes[eViewFrustumPlanes::Left];
    const FPlane& Right = ViewFrustum.Planes[eViewFrustumPlanes::Right];
    const FPlane& Top = ViewFrustum.Planes[eViewFrustumPlanes::Top];
    const FPlane& Bottom = ViewFrustum.Planes[eViewFrustumPlanes::Bottom];
    const FPlane& Far = ViewFrustum.Planes[eViewFrustumPlanes::Far];

    /* 모서리 꼭지점에 연결된 각 3개의 평면들을 확인해서 8개의 꼭지점을 가져온다. */
    OutCorners.SetNum(eViewFrustumCorners::CornerMax);
    const bool bResult =
        IntersectPlanes(Near, Left, Top, OutCorners[eViewFrustumCorners::NearTopLeft]) &&     // Near Top Left
        IntersectPlanes(Near, Right, Top, OutCorners[eViewFrustumCorners::NearTopRight]) &&    // Near Top Right
        IntersectPlanes(Near, Right, Bottom, OutCorners[eViewFrustumCorners::NearBottomRight]) && // Near Bottom Right
        IntersectPlanes(Near, Left, Bottom, OutCorners[eViewFrustumCorners::NearBottomLeft]) &&  // Near Bottom Left
        IntersectPlanes(Far, Left, Top, OutCorners[eViewFrustumCorners::FarTopLeft]) &&      // Far Top Left
        IntersectPlanes(Far, Right, Top, OutCorners[eViewFrustumCorners::FarTopRight]) &&     // Far Top Right
        IntersectPlanes(Far, Right, Bottom, OutCorners[eViewFrustumCorners::FarBottomRight]) &&  // Far Bottom Right
        IntersectPlanes(Far, Left, Bottom, OutCorners[eViewFrustumCorners::FarBottomLeft]);     // Far Bottom Left

    return bResult;
}

void UROPCommonFunctionLibrary::DrawFrustumForDebug(UWorld* InWorld, const FConvexVolume& InFrustum, const FColor InColor, const bool bDrawPersistent, const float InDuration)
{
    TArray<FVector> FrustumCorners;
    if (!GetViewFrustumCorners(InFrustum, FrustumCorners))
    {
        return;
    }

    // Near Plane 사각형 그리기
    for (int i = 0; i < 4; ++i)
    {
        DrawDebugLine(InWorld, FrustumCorners[i], FrustumCorners[(i + 1) % 4], InColor, bDrawPersistent, InDuration, 0, 1.f);
    }

    // Far Plane 사각형 그리기
    for (int i = 4; i < 8; ++i)
    {
        DrawDebugLine(InWorld, FrustumCorners[i], FrustumCorners[4 + (i + 1) % 4], InColor, bDrawPersistent, InDuration, 0, 1.f);
    }

    // Near-Far Plane 연결선 그리기
    for (int i = 0; i < 4; ++i)
    {
        DrawDebugLine(InWorld, FrustumCorners[i], FrustumCorners[i + 4], InColor, bDrawPersistent, InDuration, 0, 1.f);
    }
}

ELOPDirection UROPCommonFunctionLibrary::GetDirection(const AActor* InSourceActor, const AActor* InTargetActor, float& OutAngleDifference)
{
    OutAngleDifference = 0.0f;
    if (!InSourceActor || !InTargetActor)
    {
        UE_LOG(LogTemp, Warning, TEXT("Invalid InSource/InTarget Actor"));
        return ELOPDirection::Front;
    }

    //* Target에서 Source로 향하는 방향을 Target 기준으로 분류
    const FVector TargetToSource = InSourceActor->GetActorLocation() - InTargetActor->GetActorLocation();

    FVector2D LocalDirection;
    return GetDirectionFromVector(InTargetActor->GetActorTransform(), TargetToSource, OutAngleDifference, LocalDirection);      //*/

    /* Target의 Forward Vector
    const FVector TargetForward = InTargetActor->GetActorForwardVector();

    // Target에서 Source로 향하는 벡터 , GetSafeNormal2D로 높이 차이가 각도에 섞이는 것 방지
    const FVector TargetToSource = (InSourceActor->GetActorLocation() - InTargetActor->GetActorLocation()).GetSafeNormal2D();

    // 방향벡터가 0이면 내적 0 -> 90도, 외적 z = 0 ->90도 여서 Right가 된다. 안전하게 기본값 Front 반환
    if (TargetForward.IsNearlyZero() || TargetToSource.IsNearlyZero())
    {
        return ELOPDirection::Front;
    }

    // 위 벡터들의 각도 계산
    const float DotResult = FVector::DotProduct(TargetForward, TargetToSource);
    float AngleDifference = UKismetMathLibrary::DegAcos(DotResult);


    // 위 벡터들의 외적 계산
    const FVector CrossUpVector = FVector::CrossProduct(TargetForward, TargetToSource);

    if (CrossUpVector.Z < 0.0f)
    {
        AngleDifference = -AngleDifference;
    }


    // 45도 범위에 따라 상하좌우 방향 결정
    ELOPDirection ResultDirection = ELOPDirection::Front;

    if (AngleDifference >= -45.0f && AngleDifference <= 45.0f)
    {
        ResultDirection = ELOPDirection::Front;
    }
    else if (AngleDifference < -45.0f && AngleDifference >= -135.0f)
    {
        ResultDirection = ELOPDirection::Left;
    }
    else if (AngleDifference < -135.0f || AngleDifference > 135.0f)
    {
        ResultDirection = ELOPDirection::Back;
    }
    else
    {
        ResultDirection = ELOPDirection::Right;
    }

    OutAngleDifference = AngleDifference;

    return ResultDirection;         //*/
}

ELOPDirection UROPCommonFunctionLibrary::GetDirectionFromVector(const FTransform& BaseTransform, const FVector& WorldDirection, float& OutAngleDifference, FVector2D& OutLocalDirection, float FrontHalfAngle, float BackHalfAngle)
{
    OutAngleDifference = 0.0f;
    OutLocalDirection = FVector2D(1.0f, 0.0f);

    /* 높이 차이가 각도에 섞이지 않도록 2D로 */
    const FVector Forward = BaseTransform.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    const FVector Right = BaseTransform.GetUnitAxis(EAxis::Y).GetSafeNormal2D();
    const FVector Direction2D = WorldDirection.GetSafeNormal2D();

    /* 방향 벡터가 0이면 각도를 정할 수 없음 -> 안전하게 Front */
    if (Forward.IsNearlyZero() || Right.IsNearlyZero() || Direction2D.IsNearlyZero())
    {
        return ELOPDirection::Front;
    }

    /* 기준 로컬 2D 방향 (X = 앞쪽, Y = 오른쪽) */
    OutLocalDirection = FVector2D(FVector::DotProduct(Direction2D, Forward), FVector::DotProduct(Direction2D, Right)).GetSafeNormal();

    /* 정면 기준 각도 : 오른쪽 +, 왼쪽 - */
    const float AngleDifference = FMath::RadiansToDegrees(FMath::Atan2(OutLocalDirection.Y, OutLocalDirection.X));
    const float AbsAngle = FMath::Abs(AngleDifference);
    OutAngleDifference = AngleDifference;

    const float FrontLimit = FMath::Clamp(FrontHalfAngle, 0.0f, 180.0f);
    const float BackLimit = 180.0f - FMath::Clamp(BackHalfAngle, 0.0f, 180.0f);

    /* 앞 (경계 포함) -> 뒤 (경계 제외) -> 좌우 */
    if (AbsAngle <= FrontLimit)
    {
        return ELOPDirection::Front;
    }

    if (AbsAngle > BackLimit)
    {
        return ELOPDirection::Back;
    }

    return AngleDifference > 0.0f ? ELOPDirection::Right : ELOPDirection::Left;
}
