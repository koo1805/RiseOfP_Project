// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_TravelMotionBase.generated.h"

/**
 * 맵 이동 연출 Ability의 공통 부분 (추상. 원작 BP_Action_Teleport_Start / _End)
 *
 * 서버가 이벤트로 발동하고 그 플레이어의 클라이언트도 실행한다 (ServerInitiated).
 *  - UROPGA_TravelDeparture : 맵을 떠나기 전. 무릎 꿇고 앉으며 사라진다
 *  - UROPGA_TravelArrival   : 맵에 도착한 뒤. 앉은 채로 나타나 일어선다
 *
 * 공통으로 하는 일
 *  - 실행 중 State.Reaction.Travel(행동 차단, HUD 숨김) + State.Invulnerable(원작 Invincible) + State.Movement.Immobile
 *  - 조작 중인 머신 : 시점 조작을 잠근다
 *  - 공용 몽타주 재생. 캐릭터를 숨기고 보이는 것과 종료는 서버가 정한다 (숨김 값은 엔진이 복제)
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_TravelMotionBase : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_TravelMotionBase();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

#pragma region [Member Functions]
protected:
    /* 몽타주를 재생한 뒤 (서버와 조작 중인 클라이언트) */
    virtual void OnMotionStarted() {}

    /* 서버 : 몽타주가 끝나거나 끊겼다 */
    UFUNCTION()
    virtual void OnMotionFinished() {}

    /* 서버 : 캐릭터(장비 포함)를 모든 머신에서 숨기거나 보이게 한다 */
    void SetAvatarHidden(bool bHidden) const;

    /* 서버 : Ability를 끝낸다 */
    void FinishMotion();

    bool IsServer() const;

private:
    void SetLookInputLocked(bool bLocked);
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 재생할 몽타주 이름 (캐릭터 공용 몽타주의 키) */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FName MotionActionName;

private:
    bool bAddedImmobileTag = false;
    bool bLockedLookInput = false;
#pragma endregion
};
