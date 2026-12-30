// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/RootMotionSource.h>
#include "ROPRootMotionSource_WireFly.generated.h"

/**
 * 도착하는 높이가 출발하는 높이와 다른 포물선 이동 (UROPAbilityTask_WireFly).
 *
 * 엔진의 JumpForce는 떠난 높이로 돌아오는 포물선만 그린다.
 * 여기에 높이 차이만큼 일정하게 오르내리는 움직임을 더하면, 같은 중력으로 던져 그 높이에 떨어지는 포물선과 같아진다.
 * Height는 출발점과 도착점을 잇는 선 위로 가장 높이 뜨는 높이다.
 */
USTRUCT()
struct FROPRootMotionSource_WireFly : public FRootMotionSource_JumpForce
{
    GENERATED_BODY()

    virtual ~FROPRootMotionSource_WireFly() = default;

    /* 도착 높이 - 출발 높이 (cm) */
    UPROPERTY()
    float EndHeight = 0.f;

    virtual FRootMotionSource* Clone() const override;
    virtual bool Matches(const FRootMotionSource* Other) const override;
    virtual void PrepareRootMotion(float SimulationTime, float MovementTickTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent) override;
    virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
    virtual UScriptStruct* GetScriptStruct() const override;
    virtual FString ToSimpleString() const override;
};

template<>
struct TStructOpsTypeTraits<FROPRootMotionSource_WireFly> : public TStructOpsTypeTraitsBase2<FROPRootMotionSource_WireFly>
{
    enum
    {
        WithNetSerializer = true,
        WithCopy = true
    };
};
