// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPRootMotionSource_WireFly.h"

FRootMotionSource* FROPRootMotionSource_WireFly::Clone() const
{
    return new FROPRootMotionSource_WireFly(*this);
}

bool FROPRootMotionSource_WireFly::Matches(const FRootMotionSource* Other) const
{
    /* 부모가 구조체 종류까지 같은지 확인한다 */
    return FRootMotionSource_JumpForce::Matches(Other)
        && FMath::IsNearlyEqual(EndHeight, static_cast<const FROPRootMotionSource_WireFly*>(Other)->EndHeight, UE_KINDA_SMALL_NUMBER);
}

void FROPRootMotionSource_WireFly::PrepareRootMotion(float SimulationTime, float MovementTickTime, const ACharacter& Character, const UCharacterMovementComponent& MoveComponent)
{
    /* 이동 하나가 남은 시간보다 길면 엔진은 도착점을 지나서도 같은 속도로 더 움직인다 (프레임이 0.1초만 길어져도 3 m).
       남은 시간만큼만 움직여 도착점에서 멈춘다 */
    const float FlyTime = FMath::Clamp(Duration - GetTime(), 0.f, SimulationTime);
    if (FlyTime <= UE_SMALL_NUMBER)
    {
        RootMotionParams.Set(FTransform::Identity);
        return;
    }

    FRootMotionSource_JumpForce::PrepareRootMotion(FlyTime, MovementTickTime, Character, MoveComponent);

    if (!RootMotionParams.bHasRootMotion || Duration <= UE_SMALL_NUMBER || MovementTickTime <= UE_SMALL_NUMBER)
    {
        return;
    }

    FTransform Force = RootMotionParams.GetRootMotionTransform();
    Force.AddToTranslation(FVector(0.0, 0.0, EndHeight * FlyTime / (Duration * MovementTickTime)));
    RootMotionParams.Set(Force);
}

bool FROPRootMotionSource_WireFly::NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess)
{
    if (!FRootMotionSource_JumpForce::NetSerialize(Ar, Map, bOutSuccess))
    {
        return false;
    }

    Ar << EndHeight;
    bOutSuccess = true;
    return true;
}

UScriptStruct* FROPRootMotionSource_WireFly::GetScriptStruct() const
{
    return FROPRootMotionSource_WireFly::StaticStruct();
}

FString FROPRootMotionSource_WireFly::ToSimpleString() const
{
    return FString::Printf(TEXT("[ID:%u] FROPRootMotionSource_WireFly %s"), LocalID, *InstanceName.GetPlainNameString());
}
