// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <ActiveGameplayEffectHandle.h>
#include "ROPGA_StaminaExhausted.generated.h"

/**
 * Stamina 탈진 Ability (서버 전용)
 *
 * Stamina가 0이 되면 AttributeSet이 보내는 Event.Character.Stamina.Exhausted 이벤트로 활성화된다.
 * 활성화되어 있는 동안 탈진 GameplayEffect(질주 차단 태그 등)를 적용하고,
 * Stamina가 최대값 대비 RecoverRatio 이상으로 회복되면 Effect를 제거하고 종료한다.
 */
UCLASS()
class RISEOFP_API UROPGA_StaminaExhausted : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_StaminaExhausted();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* Stamina / MaxStamina 비율이 회복 기준을 넘었는지에 대한 이벤트 콜백 */
    UFUNCTION()
    void OnStaminaRatioChanged(bool bMatchesComparison, float CurrentRatio);

    /* 적용 중인 탈진 Effect 제거 */
    void RemoveExhaustedEffect();

private:
    /* 탈진 상태 동안 적용할 Effect (Infinite, State.Sprint.Block.Exhausted 등의 태그 부여) */
    UPROPERTY(EditDefaultsOnly, Category = "Stamina")
    TSubclassOf<UGameplayEffect> ExhaustedEffectClass;

    /* 탈진이 풀리는 Stamina 비율 (Stamina / MaxStamina). 이 값 이상으로 회복되면 종료 */
    UPROPERTY(EditDefaultsOnly, Category = "Stamina", meta = (ClampMin = "0.01", ClampMax = "1.0"))
    float RecoverRatio = 0.2f;

    /* 현재 적용 중인 탈진 Effect 핸들 */
    FActiveGameplayEffectHandle ExhaustedEffectHandle;
};
