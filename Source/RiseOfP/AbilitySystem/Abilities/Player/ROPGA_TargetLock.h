// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_TargetLock.generated.h"

class UROPTargetLockComponent;

/**
 * TargetLock Ability (조작 중인 머신 전용, LocalOnly)
 *
 * 입력을 누르면 타겟잠금 컴포넌트로 대상을 찾아 잠그고, 다시 누르면 해제한다.
 * 잠긴 동안 State.TargetLock 태그를 유지한다. 이동 컴포넌트가 이 태그를 감시해 Focus 입력 플래그를 켜고,
 * 플래그는 이동 패킷에 실려 서버로 간다. (서버는 자기 쪽 잠금 대상이 있을 때만 Focus 상태로 계산한다)
 * 대상 찾기·전환·유지 검사와 서버 전달은 UROPTargetLockComponent가 한다.
 * 대상이 사라져 컴포넌트가 잠금을 풀면 어빌리티도 끝난다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_TargetLock : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_TargetLock();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    virtual void OnNotifyAbilityInput(
        const FInputActionValue& InputActionValue,
        const FGameplayTag& InputTag,
        ETriggerEvent InputTrigger
    ) override;

private:
    UROPTargetLockComponent* GetTargetLockComponent() const;

    /* 컴포넌트의 잠금 대상이 바뀌었을 때. 해제되면 어빌리티를 끝낸다 */
    void OnLockedTargetChanged(AActor* OldTarget, AActor* NewTarget);

private:
    FDelegateHandle LockedTargetChangedHandle;
};
