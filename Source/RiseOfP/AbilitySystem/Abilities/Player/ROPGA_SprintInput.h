// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_SprintInput.generated.h"

/**
 * SprintInput Ability
 *
 * 질주 입력을 누르는 동안 State.Sprint.InputPress 태그를 유지하고, 입력을 떼면 종료한다.
 * 이동 컴포넌트가 이 태그를 감시해 질주 입력 플래그를 켜고 끈다. (UROPCharacterMovementComponent::BindAbilitySystem)
 * Stamina 소모는 서버 전용 어빌리티(UROPGA_SprintDrain)가 처리한다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_SprintInput : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_SprintInput();

private:
    virtual void OnNotifyAbilityInput(
        const FInputActionValue& InputActionValue,
        const FGameplayTag& InputTag,
        ETriggerEvent InputTrigger
    ) override;
};
