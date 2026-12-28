// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_GuardInput.generated.h"

/**
 * GuardInput Ability
 *
 * 가드 입력을 누르는 동안 State.Guard.InputPress 태그를 유지하고, 입력을 떼면 종료한다.
 * 이동 컴포넌트가 이 태그를 감시해 가드 입력 플래그를 켜고 끈다. (UROPCharacterMovementComponent::BindAbilitySystem)
 * 그 결과 가드 이동 속도와 GuardMove 로코모션이 적용된다.
 *
 * 지금은 로코모션 처리만 한다.
 * TODO : 가드 피격, 퍼펙트 가드, 가드 브레이크, 리게인 등 전투 처리
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_GuardInput : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_GuardInput();

public:
    virtual void ActivateAbility(
        const FGameplayAbilitySpecHandle Handle,
        const FGameplayAbilityActorInfo* ActorInfo,
        const FGameplayAbilityActivationInfo ActivationInfo,
        const FGameplayEventData* TriggerEventData) override;

private:
    /**
     * 지금 누른 가드가 바로 가드로 이어질 수 있는지 (서버).
     * 공격·회피·피격 도중 가드가 나올 수 없을 때 누른 것까지 퍼펙트 가드 시도로 치면,
     * 0.155초 구간은 가드가 나오기 전에 지나가고 재시도 잠금(0.5초)만 남아 가드 구간에서 다시 눌러도 일반 가드가 된다.
     */
    bool CanGuardStartNow() const;

    virtual void OnNotifyAbilityInput(
        const FInputActionValue& InputActionValue,
        const FGameplayTag& InputTag,
        ETriggerEvent InputTrigger
    ) override;
};
