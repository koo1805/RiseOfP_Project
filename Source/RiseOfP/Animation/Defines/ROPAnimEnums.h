// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "ROPAnimEnums.generated.h"

/* Animation - Locomotion State 정의 */
UENUM(BlueprintType)
enum class EROPLocomotionState : uint8
{
    Idle = 0,
    CombatMove,
    FocusMove,
    GuardMove,
    FocusWalk   
};

/* 원작 ELAITargetType : 이동 기준점 (원작 값 Self·Home·TargetPoint1이 명시됨 = 기본값은 대상으로 추정) */
UENUM(BlueprintType)
enum class EROPAINaviTargetType : uint8
{
    Target          UMETA(DisplayName = "Target (skill target)"),
    Self            UMETA(DisplayName = "Self"),
    Home            UMETA(DisplayName = "Home (not supported: same as Self)"),
    TargetPoint1    UMETA(DisplayName = "TargetPoint1 (not supported: same as Target)"),
};

/* 원작 ELAIDirectionType : 이동 중 바라볼 곳 (원작 값 PrimaryTarget·Home이 명시됨 = 기본값은 이동 방향으로 추정) */
UENUM(BlueprintType)
enum class EROPAINaviDirectionType : uint8
{
    MoveDirection   UMETA(DisplayName = "Move direction"),
    PrimaryTarget   UMETA(DisplayName = "Primary target"),
    Home            UMETA(DisplayName = "Home (not supported: move direction)"),
};