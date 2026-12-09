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
 * 잠긴 동안 LockInputConfig를 추가해 전환 입력을 이 어빌리티가 받는다 (풀리면 해제).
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

    /* 잠긴 동안만 쓰는 입력(타겟 전환)을 바인딩 / 해제한다 */
    void BindLockInput();
    void UnbindLockInput();

    /* 잠금 전용 입력 콜백. Input.Ability.TargetLock.Switch(Triggered)의 가로 값을 컴포넌트 전환 입력으로 넘긴다 */
    void OnLockInput(const FInputActionValue& InputActionValue, FGameplayTag InInputTag);

    /* 다른 트리거 이벤트는 받기만 하고 버린다 (입력 설정에서 켠 이벤트는 모두 연결돼 있어야 바인딩이 실패하지 않음) */
    void OnLockInputIgnored(const FInputActionValue& InputActionValue, FGameplayTag InInputTag) {}

private:
    /**
     * 잠긴 동안 추가하는 입력 설정 (매핑 컨텍스트 + Ability 입력 Input.Ability.TargetLock.Switch).
     * 매핑 우선순위를 AbilityContext로 두고 시점 입력과 같은 키를 쓰면, 입력 액션의 Consume Input으로
     * 기본 시점(Look) 입력이 막혀 잠긴 동안 마우스로 카메라가 돌지 않는다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Input")
    TObjectPtr<class UROPInputConfig> LockInputConfig;

    /* 바인딩한 입력 핸들 (해제용) */
    TArray<uint32> LockInputHandles;

    FDelegateHandle LockedTargetChangedHandle;
};
