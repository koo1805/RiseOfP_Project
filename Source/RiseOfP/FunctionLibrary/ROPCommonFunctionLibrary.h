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
};
