// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Abilities/Tasks/AbilityTask.h>
#include "ROPAbilityTask_WireFly.generated.h"

class UROPCharacterMovementComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FROPOnWireFlyFinished);

/**
 * 줄에 끌려 대상 쪽으로 날아가는 이동 (원작 BP_Action_SlaveArm_GrappleGun_Following)
 *
 * 지금 자리에서 Yaw 방향으로 Distance만큼 낮은 포물선으로 옮긴다. 엔진의 Root Motion Source(JumpForce)를 쓰므로
 * 이동 기록에 실려 조작 중인 클라이언트와 서버가 같은 계산을 한다.
 *
 * 끝나는 때는 실제 시간이 아니라 이동으로 센다. 서버의 원격 캐릭터는 이동 패킷이 올 때만 움직이므로,
 * 실제 시간으로 끝내면(엔진의 ApplyRootMotionJumpForce 태스크) 패킷이 몰려 올 때 서버만 덜 날아간다.
 *
 * 두 머신이 같은 이동에서 시작하게 하는 것은 만드는 쪽(UROPGA_PuppetString)이 맡는다.
 */
UCLASS()
class RISEOFP_API UROPAbilityTask_WireFly : public UAbilityTask
{
    GENERATED_BODY()

public:
    UROPAbilityTask_WireFly(const FObjectInitializer& ObjectInitializer);

    /* Yaw : 날아갈 방향(월드, 도) / Distance : 수평 거리(cm) / Speed, Gravity : 포물선을 정하는 처음 속도와 중력(cm/s, cm/s^2) */
    static UROPAbilityTask_WireFly* CreateWireFlyTask(UGameplayAbility* OwningAbility, float Yaw, float Distance, float Speed, float Gravity);

public:
    /* 끝까지 날아갔다. 어빌리티가 끊겨 멈췄을 때는 부르지 않는다 */
    UPROPERTY(BlueprintAssignable)
    FROPOnWireFlyFinished OnFinished;

protected:
    virtual void Activate() override;
    virtual void TickTask(float DeltaTime) override;
    virtual void OnDestroy(bool bInOwnerFinished) override;

private:
    float FlyYaw = 0.f;
    float FlyDistance = 0.f;
    float LaunchSpeed = 0.f;
    float FlyGravity = 0.f;

    TWeakObjectPtr<UROPCharacterMovementComponent> Movement;
    uint16 RootMotionSourceID = 0;
};
