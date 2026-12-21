// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <RootMotionModifier.h>
#include "ROPRootMotionModifier_SkillMove.generated.h"

/* 추적으로 돌 수 있는 방향. 원작 : ELTrackingDirectionType */
UENUM()
enum class EROPSkillMoveTrackingDirection : uint8
{
    /* 양쪽 다 (원작 E_NONE, E_MAX) */
    Any,
    /* 왼쪽(반시계)으로만 */
    Left,
    /* 오른쪽(시계)으로만 */
    Right,
};

/*
 * 몬스터 스킬의 회전 추적 / 이동을 처리하는 루트 모션 모디파이어.
 * 모션 워핑 노티파이(AnimNotifyState_MotionWarping)의 Root Motion Modifier로 지정해서 쓴다.
 *
 * 모디파이어는 구간마다 노티파이의 템플릿을 복제한 인스턴스로 만들어진다.
 * 구간 동안의 상태(돈 각도, 이동한 거리 등)는 이 인스턴스의 멤버로 둔다.
 *
 * 루트 모션이 켜진 애니메이션에서만 불린다.
 *
 * 원작 대응 : LAnimNotifyState_SkillMove { SkillMoveOverride } / 표 SkillMoveInfo
 */
UCLASS(meta = (DisplayName = "Skill Move (ROP)"))
class RISEOFP_API UROPRootMotionModifier_SkillMove : public URootMotionModifier
{
    GENERATED_BODY()

public:
    UROPRootMotionModifier_SkillMove(const FObjectInitializer& ObjectInitializer);

public:
    /* 이 프레임의 루트 모션(메시 컴포넌트 공간)을 받아 고친 값을 돌려준다 */
    virtual FTransform ProcessRootMotion(const FTransform& InRootMotion, float DeltaSeconds) override;

    /* 구간이 시작 / 끝날 때 불린다. 끝날 때 디버그 로그를 남긴다 */
    virtual void OnStateChanged(ERootMotionModifierState LastState) override;

private:
    /* 워핑 대상의 지금 위치를 구한다. 대상이 없으면 false */
    bool FindTargetLocation(FVector& OutLocation) const;

    /* 지금 바라보는 방향에서 대상 방향까지의 각도(도, -180 ~ 180, 왼쪽 음수 / 오른쪽 양수)를 구한다. 대상이 없으면 false */
    bool CalcYawToTarget(float& OutYawToTarget) const;

    /* 같이 활성인 SkillMove 구간 중 더 늦게 시작한 추적 구간이 있는지. 있으면 이 구간은 추적하지 않는다 */
    bool IsTrackingOverriddenByLaterWindow() const;

    /* 대상이 추적 포기 각도 밖에 있는지 */
    bool IsTargetOutOfGiveUpRange(float YawToTarget) const;

    /* 이 프레임에 대상 쪽으로 더 돌 각도(도, 왼쪽 음수 / 오른쪽 양수)를 구한다 */
    float CalcTrackingYawDelta(float YawToTarget, float DeltaSeconds) const;

    /* 구간이 얼마나 진행됐는지 (0 ~ 1). 구간이 끝났을 때 정확히 1이 되도록 한 프레임 앞을 내다본다 */
    float CalcWindowProgress() const;

    /* 이 프레임에 고정 각도 회전으로 돌 각도(도)를 구한다. 구간 전체에 걸쳐 RotateAngle만큼 고르게 돈다 */
    float CalcFixedYawDelta() const;

    /* 이 프레임에 앞으로 더 갈 거리(cm, 뒤로는 음수)를 구한다 */
    float CalcForwardMoveDistance(float DeltaSeconds) const;

    /* 이 프레임에 대상 쪽으로 갈 이동량(월드, 수평)을 구한다. 대상이 없거나 이미 멈출 거리 안이면 0 */
    FVector CalcMoveToTargetDelta(float DeltaSeconds) const;

    /* 월드 방향 벡터를 루트 모션이 쓰는 공간(메시 컴포넌트 공간)으로 바꾼다 */
    FVector ConvertWorldToRootMotionSpace(const FVector& WorldVector) const;

    /* 돌 각도를 총 회전량 상한(RotateLimit) 안으로 줄인다 */
    float ClampYawDeltaByRotateLimit(float YawDelta) const;

    /* 이 구간에서 돈 각도 / 이동한 거리를 로그로 남긴다 (콘솔 변수 ROP.Debug.SkillMove) */
    void LogWindowResult() const;

private:
    /* 바라볼 대상의 모션 워핑 대상 이름 (어빌리티가 모션 워핑 컴포넌트에 넣어 둔 이름) */
    UPROPERTY(EditAnywhere, Category = "Target")
    FName WarpTargetName = TEXT("SkillTarget");

    /*
     * 애니메이션 자체의 루트 회전을 버린다. 켜면 구간 동안 이 모디파이어가 만든 회전만 적용된다.
     * 원작 : IgnoreRootMotion_Rotation
     */
    UPROPERTY(EditAnywhere, Category = "Rotation")
    bool bIgnoreRootMotionRotation = false;

    /*
     * 구간 동안 정해진 각도만큼 돈다. 대상과 상관없이 구간 처음부터 끝까지 고르게 나눠 돈다.
     * 원작 : RotateAngleUse
     */
    UPROPERTY(EditAnywhere, Category = "Rotation")
    bool bRotateFixedAngle = false;

    /* 구간 동안 돌 각도(도, 왼쪽 음수 / 오른쪽 양수). 원작 : RotateAngle */
    UPROPERTY(EditAnywhere, Category = "Rotation", meta = (EditCondition = "bRotateFixedAngle"))
    float RotateAngle = 0.f;

    /* 구간 동안 대상 쪽으로 돌아선다. 원작 : RotateTrackingUse */
    UPROPERTY(EditAnywhere, Category = "Rotation")
    bool bRotateTracking = true;

    /* 대상 쪽으로 도는 속도(도/초). 원작 : RotateTrackingSpeed */
    UPROPERTY(EditAnywhere, Category = "Rotation", meta = (EditCondition = "bRotateTracking", ClampMin = "0.0"))
    float RotateTrackingSpeed = 240.f;

    /*
     * 대상을 정면에서 이만큼 비껴 바라본다(도, 양수 = 대상의 오른쪽). 0이면 대상을 정면으로 본다.
     * 원작 값에 350처럼 한 바퀴에 가까운 값이 있다 (= -10도). 각도 차이를 구할 때 알아서 접힌다.
     * 원작 : RotateTrackingRotateAngleOffset
     */
    UPROPERTY(EditAnywhere, Category = "Rotation", meta = (EditCondition = "bRotateTracking"))
    float RotateTrackingAngleOffset = 0.f;

    /*
     * 구간 동안 추적으로 돌 수 있는 각도의 상한(도). 구간을 시작한 방향에서 좌우로 이 각도까지만 돈다.
     * 0이면 제한 없음.
     * 원작 : RotateLimit
     */
    UPROPERTY(EditAnywhere, Category = "Rotation", meta = (EditCondition = "bRotateTracking", ClampMin = "0.0"))
    float RotateLimit = 0.f;

    /*
     * 추적을 포기하는 각도(도, 정면을 가운데로 한 전체 폭). 대상이 이 범위 밖으로 나가면 그 구간의 남은 시간 동안 추적하지 않는다.
     * 예) 180 = 정면 좌우 90도 밖(등 뒤)으로 가면 포기. 360이면 포기하지 않음.
     * 원작 : RotateTrackingGiveUpDegree
     */
    UPROPERTY(EditAnywhere, Category = "Rotation", meta = (EditCondition = "bRotateTracking", ClampMin = "0.0", ClampMax = "360.0"))
    float RotateTrackingGiveUpDegree = 360.f;

    /*
     * 추적으로 돌 수 있는 방향. Left / Right면 그 방향으로 돌아야 할 때만 돌고, 반대쪽으로 돌아야 하면 돌지 않는다.
     * 원작 : RotateTrackingDirection
     */
    UPROPERTY(EditAnywhere, Category = "Rotation", meta = (EditCondition = "bRotateTracking"))
    EROPSkillMoveTrackingDirection RotateTrackingDirection = EROPSkillMoveTrackingDirection::Any;

    /*
     * 애니메이션 자체의 루트 이동을 버린다. 켜면 구간 동안 이 모디파이어가 만든 이동만 적용된다.
     * 원작 : IgnoreRootMotion_Move
     */
    UPROPERTY(EditAnywhere, Category = "Move")
    bool bIgnoreRootMotionMove = false;

    /* 구간 동안 애니메이션 이동에 더해 바라보는 방향으로 더 이동한다. 원작 : MoveEnable */
    UPROPERTY(EditAnywhere, Category = "Move")
    bool bMoveForward = false;

    /*
     * 더 이동할 거리(cm). 구간 처음부터 끝까지 고르게 나눠 간다. 음수면 뒤로 간다.
     * 0이면 거리 없이 구간 내내 MoveSpeed로 간다.
     * 원작 : MoveDistance
     */
    UPROPERTY(EditAnywhere, Category = "Move", meta = (EditCondition = "bMoveForward"))
    float MoveDistance = 0.f;

    /*
     * 이동 속도(cm/초). MoveDistance가 0일 때만 쓴다. (MoveDistance가 있으면 거리와 구간 길이로 속도가 정해진다)
     * 원작 : MoveSpeed
     */
    UPROPERTY(EditAnywhere, Category = "Move", meta = (EditCondition = "bMoveForward", ClampMin = "0.0"))
    float MoveSpeed = 500.f;

    /*
     * 구간 동안 애니메이션 이동에 더해 대상 쪽으로 다가간다. 켜면 bMoveForward의 이동은 적용하지 않는다.
     * 원작 : MoveToTargetUse
     */
    UPROPERTY(EditAnywhere, Category = "Move")
    bool bMoveToTarget = false;

    /* 대상 쪽으로 다가가는 속도(cm/초). 원작 : MoveToTargetSpeed */
    UPROPERTY(EditAnywhere, Category = "Move", meta = (EditCondition = "bMoveToTarget", ClampMin = "0.0"))
    float MoveToTargetSpeed = 300.f;

    /*
     * 대상 앞에서 멈출 거리(cm). 자기 캡슐 겉면에서 대상 위치까지 이 거리가 되면 더 다가가지 않는다.
     * 원작 : MoveToTargetOffsetDistance
     */
    UPROPERTY(EditAnywhere, Category = "Move", meta = (EditCondition = "bMoveToTarget", ClampMin = "0.0"))
    float MoveToTargetOffsetDistance = 0.f;

private:
    /* 이 구간에서 지금까지 추적으로 돈 각도(도, 왼쪽 음수 / 오른쪽 양수). 구간마다 인스턴스가 새로 만들어져 0에서 시작한다 */
    float AccumulatedTrackingYaw = 0.f;

    /* 이 구간에서 추적을 포기했는지. 한 번 포기하면 구간이 끝날 때까지 유지된다 */
    bool bTrackingGivenUp = false;

    /* 이 구간에서 지금까지 고정 각도 회전으로 돈 각도(도) */
    float AccumulatedFixedYaw = 0.f;

    /* 이 구간에서 지금까지 이 모디파이어가 더한 이동 거리(cm, 뒤로는 음수) */
    float AccumulatedAddedMove = 0.f;
};
