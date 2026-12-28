// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_Land.generated.h"

class UROPAbilityTask_TrackInputWindow;
class UAbilityTask_PlayMontageAndWait;

/**
 * 착지 Ability
 *
 * 이동 컴포넌트가 보내는 Event.Character.Movement.Landed로 발동한다 (EventMagnitude = 떨어진 높이 cm).
 * 높이에 따라 착지 몽타주를 고르고 (액션 그룹의 Land_Light / Land_Heavy, 원작 공용 동작 이름),
 * 재생하는 동안 State.Reaction.Landing을 붙인다. 몽타주가 끝나면 끝난다.
 *
 *  - MinLandingHeight 미만         : 발동하지 않는다 (원작 FallingMotionTransitionInfo _least_landing_height 80)
 *  - HeavyLandingHeight 미만       : 약착지 (Land_Light)
 *  - HeavyLandingHeight 이상       : 강착지 (Land_Heavy). 기준 높이는 원작 데이터에서 찾지 못해 낙하 피해가 시작되는 7 m로 둔 추정값이다
 *
 * 이동 : bStopMovement가 켜져 있으면 실행 중 State.Movement.Immobile을 붙여 걷지 못하게 한다.
 *        몽타주의 이동 허용 구간(InputWindow.Allow.Move)에서 이동 입력이 들어오면 어빌리티가 끝나며 풀린다 (Move Cancel).
 *        (강착지 애니는 루트 모션이라 그 자체로 걷기 입력이 먹지 않는다. 약착지 애니는 루트 모션이 없다)
 *
 * 네트워크 (LocalPredicted + 서버 주도 종료) : 낙하 Ability(UROPGA_Falling)와 같다.
 *  - 조작 중인 머신이 자기 착지 이동에서 발동하고, 높이는 발동 요청에 실려 서버로 간다 (서버는 자기 Landed 이벤트로는 발동하지 않는다).
 *  - 높이는 지금 몽타주 선택에만 쓴다. 낙하 피해를 넣을 때는 서버가 자기 이동 컴포넌트의 값으로 따로 계산해야 한다.
 *  - 서버의 낙하 Ability가 아직 끝나지 않았을 수 있어 발동하면서 취소한다.
 */
UCLASS()
class RISEOFP_API UROPGA_Land : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_Land();

public:
    /* 높이가 MinLandingHeight 미만이면 발동하지 않는다 */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;

    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    /* 착지 몽타주의 입력 구간 (이동 허용, 회피 등) */
    virtual bool IsInputWindowOpen(const FGameplayTag& WindowTag) const override;

    /* 강착지 몽타주의 가드 구간에서 가드 키로 끊을 수 있다 (약착지 몽타주에는 원작에도 가드 구간이 없다) */
    virtual bool CanEndByGuardInput() const override { return true; }

private:
    /* 이동 정지와 착지 몽타주를 시작한다 (한 번만) */
    void StartLanding();

    /* 서버의 원격 플레이어 : 서버 자신의 착지 이벤트를 받았다 */
    UFUNCTION()
    void OnServerLanded(FGameplayEventData Payload);

    /* 서버의 원격 플레이어 : 착지 이벤트 없이 낙하가 끝났는지 주기 확인 */
    void CheckServerLanded();

    /* 아바타가 지금 낙하 모드인지 (이 머신의 이동 컴포넌트 기준) */
    bool IsAvatarFalling() const;

    UFUNCTION()
    void OnLandMontageFinished();

    UFUNCTION()
    void OnLandMontageCancelled();

    /* 이동 컴포넌트의 낙하 추적 로그와 같은 스위치 (ROP.Debug.Falling) */
    static bool IsFallingDebugEnabled();

private:
    /* 이 높이(cm) 미만으로 떨어졌으면 착지 동작을 하지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Land", meta = (ClampMin = "0.0"))
    float MinLandingHeight = 80.f;

    /* 이 높이(cm) 이상 떨어졌으면 강착지 */
    UPROPERTY(EditDefaultsOnly, Category = "Land", meta = (ClampMin = "0.0"))
    float HeavyLandingHeight = 700.f;

    /* 착지 몽타주의 액션 그룹 동작 이름 (원작 공용 동작 이름) */
    UPROPERTY(EditDefaultsOnly, Category = "Land")
    FName LightLandActionName = TEXT("Land_Light");

    UPROPERTY(EditDefaultsOnly, Category = "Land")
    FName HeavyLandActionName = TEXT("Land_Heavy");

    /* 켜면 착지 동작 중 걷지 못한다 (State.Movement.Immobile). 이동 허용 구간에서 이동 입력으로 풀린다 */
    UPROPERTY(EditDefaultsOnly, Category = "Land")
    bool bStopMovement = true;

private:
    UPROPERTY()
    TObjectPtr<UROPAbilityTask_TrackInputWindow> InputWindowTask;

    UPROPERTY()
    TObjectPtr<UAbilityTask_PlayMontageAndWait> LandMontageTask;

    bool bAddedImmobileTag = false;

    /* 서버의 원격 플레이어가 자기 착지를 기다리는 동안 낙하가 끝났는지 확인하는 간격 (초) */
    UPROPERTY(EditDefaultsOnly, Category = "Land", meta = (ClampMin = "0.01"))
    float LandingWaitCheckInterval = 0.05f;

    /* 재생할 착지 몽타주 (발동 때 정하고 StartLanding에서 재생) */
    UPROPERTY()
    TObjectPtr<UAnimMontage> PendingLandMontage;

    /* StartLanding을 했는지 */
    bool bLandingStarted = false;

    FTimerHandle LandingWaitTimerHandle;
};
