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