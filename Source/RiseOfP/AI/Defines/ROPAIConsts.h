// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>

namespace BBKey
{
    /* inline : 이 헤더를 include한 cpp마다 사본이 생기지 않게 */
    inline const FName TargetActorKey(TEXT("TargetActor"));
    inline const FName StrafeTargetPositionKey(TEXT("StrafeTargetPosition"));
    inline const FName TargetDistanceKey(TEXT("TargetDistance"));
    inline const FName TargetAngleKey(TEXT("TargetAngle"));
    inline const FName HomeLocationKey(TEXT("HomeLocation"));
    inline const FName IsReturningKey(TEXT("IsReturning"));
    inline const FName CanCounterKey(TEXT("CanCounter"));
    inline const FName RoamLocationKey(TEXT("RoamLocation"));
    inline const FName SkillRangeFailKey = TEXT("SkillRangeFail");
}