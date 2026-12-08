// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_SprintDrain.generated.h"

/**
 * 질주 이동 중 Stamina 소모 Ability (서버 전용)
 *
 * 이동 컴포넌트가 서버에서 "실제로 질주 이동 중"이라고 판정한 구간 동안만 활성화된다.
 *  - Event.Character.Movement.SprintStart : 활성화, Stamina 소모 Effect 적용
 *  - Event.Character.Movement.SprintEnd   : 종료, Stamina 소모 Effect 제거
 *
 * 질주 입력(UROPGA_SprintInput)과 분리되어 있다. 클라이언트가 질주 어빌리티를 실행했는지와 무관하게
 * 서버가 확인한 이동만 기준으로 하므로, 이동 패킷의 질주 플래그만 조작해도 Stamina는 똑같이 소모된다.
 * 소모 GE를 통해 State.Sprint.Sprinting 태그가 부여된다. 
 */
UCLASS()
class RISEOFP_API UROPGA_SprintDrain : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_SprintDrain();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* 질주 이동 종료 이벤트 수신 콜백 */
    UFUNCTION()
    void OnSprintEndEvent(FGameplayEventData Payload);

private:
    /* Avatar의 이동 컴포넌트가 지금 실제로 질주 이동 중인지 여부 */
    bool IsAvatarActuallySprinting() const;

private:
    /* Stamina 소모 Effect 제거 */
    void RemoveSprintDrainEffect();

private:
    /* 현재 적용 중인 Stamina 소모 Effect 핸들 */
    FActiveGameplayEffectHandle SprintDrainEffectHandle;

private:
    /* Stamina 소모 Effect (질주 이동 중에만 서버에서 적용) */
    UPROPERTY(EditDefaultsOnly, Category = "Sprint")
    TSubclassOf<UGameplayEffect> SprintDrainEffectClass;
};
