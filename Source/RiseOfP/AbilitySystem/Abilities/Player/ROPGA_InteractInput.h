// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_InteractInput.generated.h"

/**
 * 상호작용 입력 Ability (조작 중인 머신 전용, LocalOnly)
 *
 * 상호작용 키(Input.Ability.Interact)를 누르면
 *  1. 상호작용자 캡슐(UROPInteractorComponent)로 대상을 다시 고르고 (누른 순간의 몸 방향 반영)
 *  2. 대상이 돌려준 이벤트 태그(예 : Event.Interact.Revive)로 자기 ASC에 게임플레이 이벤트를 보낸다 (Target = 대상)
 *  3. 바로 끝난다
 *
 * 실제 상호작용은 그 이벤트로 발동하는 Ability(UROPGA_InteractBase 자식, LocalPredicted)가 한다.
 * 이벤트로 발동하는 예측 Ability는 엔진이 발동 요청과 함께 이벤트 데이터(대상)를 서버로 보낸다.
 */
UCLASS()
class RISEOFP_API UROPGA_InteractInput : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_InteractInput();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
};
