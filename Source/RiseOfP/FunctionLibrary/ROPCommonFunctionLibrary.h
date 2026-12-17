// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Kismet/BlueprintFunctionLibrary.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include "ROPCommonFunctionLibrary.generated.h"

/**
 * 프로젝트 공용 함수 모음
 */
UCLASS()
class RISEOFP_API UROPCommonFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
	
public:
    /* 3개의 평면이 교차하는 특정 교차점 위치 반환 */
    static bool IntersectPlanes(const FPlane& P1, const FPlane& P2, const FPlane& P3, FVector& OutPoint);

    /* 뷰 프러스텀 모서리 구하기(ViewFrustum은 eViewFrustumPlanes순서 지켜야함, OutCorners는 eViewFrustumCorners순서로 반환) */
    static bool GetViewFrustumCorners(const FConvexVolume& ViewFrustum, TArray<FVector>& OutCorners);

    /* 디버깅용 프러스텀 그리기 */
    static void DrawFrustumForDebug(UWorld* InWorld, const FConvexVolume& InFrustum, const FColor InColor = FColor::Red, const bool bDrawPersistent = false, const float InDuration = 2.f);

    /* Target 기준 Source 액터 방향과 각도 반환 함수 */
    static ELOPDirection GetDirection(const AActor* InSourceActor, const AActor* InTargetActor, float& OutAngleDifference);

    /* 기준 Transform에서 본 방향 벡터의 4방향과 각도 반환 (높이 차이는 무시)
       - BaseTransform  : 기준 (피격 방향이면 맞는 캐릭터, 리와인드 때는 되감은 Transform)
       - WorldDirection : 기준 -> 대상 쪽 월드 방향 (공격자 위치, 휘두른 방향, 맞은 위치 등)
       - OutAngleDifference : 정면 기준 각도 (오른쪽 +, 왼쪽 -, -180 ~ 180)
       - OutLocalDirection  : 기준 로컬 2D 방향 (X = 앞쪽 / Y = 오른쪽, 길이 1)
       - FrontHalfAngle / BackHalfAngle : 앞 / 뒤로 보는 반각 (기본 45도), 나머지가 좌우
       방향을 알 수 없으면 Front, 각도 0, (1, 0) */
    static ELOPDirection GetDirectionFromVector(const FTransform& BaseTransform, const FVector& WorldDirection,
        float& OutAngleDifference, FVector2D& OutLocalDirection, float FrontHalfAngle = 45.0f, float BackHalfAngle = 45.0f);
};
