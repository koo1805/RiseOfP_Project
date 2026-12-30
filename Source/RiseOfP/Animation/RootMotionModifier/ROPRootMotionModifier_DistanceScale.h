// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <RootMotionModifier.h>
#include "ROPRootMotionModifier_DistanceScale.generated.h"

/*
 * 대상과의 거리에 맞춰 루트 모션의 이동량을 늘리거나 줄이는 모디파이어.
 * 구간이 끝날 때 대상 앞 OffsetDistance에 서도록, 구간의 루트 모션 이동량에 배율을 곱한다.
 * 모션 워핑 노티파이(AnimNotifyState_MotionWarping)의 Root Motion Modifier로 지정해서 쓴다.
 *
 * 예) 구간의 이동량 540 cm, 대상까지 500 cm, OffsetDistance 300 -> 200 cm만 간다 (배율 0.37)
 *
 * 배율은 구간이 시작될 때 한 번만 정한다. 구간 도중 대상이 움직인 만큼은 다음 구간에서 따라잡는다.
 * (프레임마다 다시 구하면, 좌우로 꺾는 동작은 옆 이동만 남은 구간 끝에서 배율이 치솟아 옆으로 튕겨 나간다)
 * 회전과 높이(Z)는 바꾸지 않는다. 방향은 애니메이션과 Skill Move (ROP)가 정한다.
 * 루트 모션이 켜진 애니메이션에서만 불리고, 워핑 대상이 없으면 아무것도 하지 않는다.
 *
 * 원작 대응 : LAnimNotifyState_DistanceRootMotionScaling { Scaling_Min, Scaling_Max, Offset_Distance_From_Taget }
 */
UCLASS(meta = (DisplayName = "Distance Scale (ROP)"))
class RISEOFP_API UROPRootMotionModifier_DistanceScale : public URootMotionModifier
{
    GENERATED_BODY()

public:
    UROPRootMotionModifier_DistanceScale(const FObjectInitializer& ObjectInitializer);

public:
    /* 이 프레임의 루트 모션(메시 컴포넌트 공간)을 받아 고친 값을 돌려준다 */
    virtual FTransform ProcessRootMotion(const FTransform& InRootMotion, float DeltaSeconds) override;

    /* 구간이 시작 / 끝날 때 불린다. 끝날 때 디버그 로그를 남긴다 */
    virtual void OnStateChanged(ERootMotionModifierState LastState) override;

private:
    /* 대상까지의 수평 벡터(월드)를 구한다. 대상이 없으면 false */
    bool CalcVectorToTarget(FVector& OutToTarget) const;

    /* 구간에 곱할 배율. 대상이 없거나 구간의 이동이 거의 없으면 1 */
    float CalcScale() const;

    /* 구간이 끝났을 때 실제로 간 거리와 대상까지의 거리를 로그로 남긴다 */
    void LogWindowResult() const;

public:
    /* 거리를 맞출 워핑 대상 이름. 몬스터 스킬 Ability가 발동할 때 넣는다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance Scale")
    FName WarpTargetName = TEXT("SkillTarget");

    /* 배율의 최소값. 0이면 완전히 멈출 수 있다 (원작 Scaling_Min) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance Scale", meta = (ClampMin = "0.0"))
    float ScaleMin = 0.f;

    /* 배율의 최대값 (원작 Scaling_Max) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance Scale", meta = (ClampMin = "0.0"))
    float ScaleMax = 2.f;

    /* 구간이 끝날 때 대상과 둘 거리(cm, 중심 사이). 음수면 대상을 그만큼 지나친다 (원작 Offset_Distance_From_Taget) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Distance Scale")
    float OffsetDistance = 0.f;

private:
    /* 이번 구간에 곱하는 배율. 구간이 시작될 때 정한다 */
    float Scale = 1.f;
};
