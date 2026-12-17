// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once
#include <CoreMinimal.h>
#include "ROPGlobalEnums.generated.h"

/* 뷰 프러스텀 평면 정의 */
enum eViewFrustumPlanes
{
    Near = 0,
    Left,
    Right,
    Top,
    Bottom,
    Far,
    PlaneMax
};

/* 뷰 프러스텀 꼭지점 정의 */
enum eViewFrustumCorners
{
    NearTopLeft = 0,
    NearTopRight,
    NearBottomRight,
    NearBottomLeft,
    FarTopLeft,
    FarTopRight,
    FarBottomRight,
    FarBottomLeft,
    CornerMax
};

/* 방향 정의 */
UENUM(BlueprintType)
enum class ELOPDirection : uint8
{
    Front = 0,
    Left,
    Right,
    Back
};

/* 감지용 */
enum class TeamId : uint8
{
    Player = 0,
    Monster,
    NPC
};