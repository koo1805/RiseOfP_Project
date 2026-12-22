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
    virtual void OnNotifyAbilityInput(
        const FInputActionValue& InputActionValue,
        const FGameplayTag& InputTag,
        ETriggerEvent InputTrigger
    ) override;
};
