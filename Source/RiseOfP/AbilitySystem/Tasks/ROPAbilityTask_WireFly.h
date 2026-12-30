// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Abilities/Tasks/AbilityTask.h>
#include <AbilitySystem/Defines/ROPPlayerComboStructs.h>
#include "ROPAbilityTask_WireFly.generated.h"

class UROPCharacterMovementComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FROPOnWireFlyFinished);

/**
 * 줄에 끌려 대상 쪽으로 날아가는 이동 (원작 BP_Action_SlaveArm_GrappleGun_Following)
 *
 * 지금 자리에서 FlyMove가 정한 곳까지 낮은 포물선으로 옮긴다. Root Motion Source(FROPRootMotionSource_WireFly)를 쓰므로
 * 이동 기록에 실려 조작 중인 클라이언트와 서버가 같은 계산을 한다.
 *
 * 멈추는 것은 조작 중인 머신이 정한다 : 끝까지 감 / 벽에 막힘 / 대상에 닿음.
 * 멈추면 다음 이동부터 "날아가는 중" 표시(EROPMovementInputFlags::WireFly)가 빠지고, 서버는 표시가 빠진 그 이동에서 같이 멈춘다.
 * 서버가 스스로 정하지 않는 이유 : 지연만큼 대상 위치가 달라 멈추는 자리가 어긋난다.
 *
 * 두 머신이 같은 이동에서 시작하게 하는 것은 만드는 쪽(UROPGA_PuppetString)이 맡는다.
 */
UCLASS()
class RISEOFP_API UROPAbilityTask_WireFly : public UAbilityTask
{
    GENERATED_BODY()

public:
    UROPAbilityTask_WireFly(const FObjectInitializer& ObjectInitializer);

    /* FlyMove : 날아갈 포물선
       Target, StopDistance : 이 대상과의 수평 거리가 StopDistance(cm)가 되면 닿은 것으로 보고 멈춘다 */
    static UROPAbilityTask_WireFly* CreateWireFlyTask(UGameplayAbility* OwningAbility, const FROPWireFlyPayload& FlyMove, const ACharacter* Target, float StopDistance);

public:
    /* 날아가기가 끝났다. 어빌리티가 끊겨 멈췄을 때는 부르지 않는다 */
    UPROPERTY(BlueprintAssignable)
    FROPOnWireFlyFinished OnFinished;

    /* 대상과 겹치지 않게 닿기 직전 이동에서 멈춘다. 도착하자마자 대상에 막혀야 하는 동작(점프 스매시)으로 이어질 때 켠다.
       끄면 닿는 거리에 가장 가까운 이동에서 멈춘다 (이동 하나의 절반까지 더 들어갈 수 있다) */
    bool bStopBeforeTouch = false;

protected:
    virtual void Activate() override;
    virtual void TickTask(float DeltaTime) override;
    virtual void OnDestroy(bool bInOwnerFinished) override;

private:
    /* 조작 중인 머신 : 대상에 닿았는지. 이동 한 번(약 40 cm)을 더 가면 지나치므로 그 절반만큼 앞에서 닿은 것으로 본다 */
    bool HasReachedTarget(float DeltaTime) const;

private:
    FROPWireFlyPayload Move;

    TWeakObjectPtr<const ACharacter> FlyTarget;
    float TargetStopDistance = 0.f;

    TWeakObjectPtr<UROPCharacterMovementComponent> Movement;
};
