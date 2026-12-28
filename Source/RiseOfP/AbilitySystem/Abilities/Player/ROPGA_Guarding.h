// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_Guarding.generated.h"

/**
 * 실제 가드 상태 Ability (서버 전용)
 *
 * 이동 컴포넌트가 서버에서 "실제로 가드 상태"라고 판정한 구간 동안만 활성화된다.
 *  - Event.Character.Movement.GuardStart : 활성화, 가드 상태 Effect 적용
 *  - Event.Character.Movement.GuardEnd   : 종료, 가드 상태 Effect 제거
 *
 * 가드 입력(UROPGA_GuardInput, State.Guard.InputPress)과 분리되어 있다.
 * 가드 키를 누르고 있어도 행동(무기 교체 등) 중에는 가드 상태가 아니므로 이 어빌리티는 꺼져 있고,
 * 행동이 끝나 실제로 가드 자세가 되는 순간 켜진다.
 * 가드 상태 GE를 통해 State.Guard.Guarding 태그가 부여된다. (GE가 부여하는 태그라 클라이언트로 복제된다)
 * 가드 피격 판정 등 전투 처리는 State.Guard.Guarding을 기준으로 한다.
 */
UCLASS()
class RISEOFP_API UROPGA_Guarding : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_Guarding();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* 가드 상태 종료 이벤트 수신 콜백 */
    UFUNCTION()
    void OnGuardEndEvent(FGameplayEventData Payload);

private:
    /* Avatar의 이동 컴포넌트가 지금 실제로 가드 상태인지 여부 */
    bool IsAvatarActuallyGuarding() const;

private:
    /* 가드 상태 Effect 제거 */
    void RemoveGuardingEffect();

private:
    /* 현재 적용 중인 가드 상태 Effect 핸들 */
    FActiveGameplayEffectHandle GuardingEffectHandle;

    /* 일반 가드 구간(DefenseWindow.Guard)을 열었는지 -> 연 만큼만 닫기 */
    bool bGuardWindowOpened = false;

    /* 가드 키를 떼서 스스로 끝내는 중인지 -> 방어 구간을 GuardReleaseLingerTime만큼 늦게 닫는다 */
    bool bReleasedByInput = false;

    /* 가드 키를 뗀 뒤에도 방어가 유지되는 시간(초).
       원작 BP_Action_Guard는 가드를 스스로 풀면 Stance_Guard 상태를 0.1초 더 붙인다 (다른 행동·피격에 끊긴 경우는 아님) */
    UPROPERTY(EditDefaultsOnly, Category = "Guard", meta = (ClampMin = "0.0", ClampMax = "0.5"))
    float GuardReleaseLingerTime = 0.1f;

private:
    /* 가드 상태 Effect (State.Guard.Guarding 태그를 부여하는 지속형 GE. 실제 가드 상태일 때만 서버에서 적용) */
    UPROPERTY(EditDefaultsOnly, Category = "Guard")
    TSubclassOf<UGameplayEffect> GuardingEffectClass;
};
