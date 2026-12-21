// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_Falling.generated.h"

/**
 * 낙하 Ability
 *
 * 이동 컴포넌트가 보내는 Event.Character.Movement.FallStart로 발동하고 (발밑 일정 높이 안에 바닥이 없는 낙하),
 * 낙하 몽타주(액션 그룹의 Falling, 원작 MT_Falling : Default -> Loop 반복)를 재생하며 State.Reaction.Falling을 붙인다.
 * 착지(Event.Character.Movement.Landed)하면 끝난다. 착지 동작은 착지 Ability(UROPGA_Land)가 맡는다.
 *
 * 네트워크 (LocalPredicted + 서버 주도 종료)
 *  - 이벤트로 발동되는 예측 어빌리티는 조작 중인 머신에서만 발동한다 (엔진 HasNetworkAuthorityToActivateTriggeredAbility).
 *    플레이어 : 클라이언트가 자기 이동에서 발동하고 서버에 요청한다. 서버는 자기 FallStart 이벤트로는 발동하지 않는다.
 *    몬스터   : 서버가 조종하므로 서버에서 발동한다.
 *  - 종료는 각 머신이 자기 이동 컴포넌트의 Landed 이벤트로 스스로 한다 (같은 이동에서 끝난다. bServerDrivenEnd).
 *  - 서버의 발동 요청 도착 시점은 이동 패킷과 순서가 보장되지 않는다.
 *      · 요청이 먼저 온 경우 : 서버는 아직 낙하 전이다. 이어서 낙하 -> 착지하면 Landed로 끝난다.
 *      · 요청이 늦게 온 경우 (짧은 낙하 + 지연) : 서버는 이미 착지했다. Landed가 다시 오지 않으므로
 *        낙하 중이 아닌 상태가 NotFallingGraceTime 이어지면 스스로 끝낸다 (CheckStillFalling).
 */
UCLASS()
class RISEOFP_API UROPGA_Falling : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_Falling();

public:
    /* 낙하 몽타주가 없는 캐릭터는 낙하 대상이 아니다 (원작에 낙하 몽타주가 없는 몬스터 : 곰, 리더 등. 하던 자세로 떨어진다) */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* 하던 행동을 끊고 낙하 몽타주를 시작한다 (한 번만) */
    void StartFalling();

    /* 서버의 원격 플레이어 : 클라이언트가 행동을 끊은 뒤의 첫 이동을 처리하기 직전 (이동 컴포넌트 OnServerReactionInputStarted) */
    void OnServerReactionInputStarted();

    /* 서버의 원격 플레이어 : 위 알림 연결을 푼다 */
    void UnbindServerReactionInput();

    /* 아바타의 이동 컴포넌트 */
    class UROPCharacterMovementComponent* GetROPMovement() const;

    /* 착지 이벤트 (이 머신의 이동 컴포넌트가 보냄) */
    UFUNCTION()
    void OnLanded(FGameplayEventData Payload);

    /* 주기 확인 : 낙하 중이 아닌 상태가 이어지면 끝낸다 (착지 이벤트를 받지 못하는 경우의 안전장치) */
    void CheckStillFalling();

    /* 아바타가 지금 낙하 모드인지 (이 머신의 이동 컴포넌트 기준) */
    bool IsAvatarFalling() const;

    /* 이 머신의 이동 컴포넌트가 지금 낙하의 시작을 이미 알렸는지 */
    bool HasServerNotifiedFallStart() const;

    /* 이동 컴포넌트의 낙하 추적 로그와 같은 스위치 (ROP.Debug.Falling) */
    static bool IsFallingDebugEnabled();

private:
    /* 낙하 몽타주의 액션 그룹 동작 이름 (원작 공용 동작 이름). 없으면 몽타주 없이 상태 태그만 유지한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Falling")
    FName FallingActionName = TEXT("Falling");

    /* 낙하 중인지 확인하는 간격 (초) */
    UPROPERTY(EditDefaultsOnly, Category = "Falling", meta = (ClampMin = "0.02"))
    float FallingCheckInterval = 0.1f;

    /* 낙하 중이 아닌 상태가 이 시간(초) 이어지면 착지 이벤트 없이도 끝낸다 */
    UPROPERTY(EditDefaultsOnly, Category = "Falling", meta = (ClampMin = "0.0"))
    float NotFallingGraceTime = 0.3f;

private:
    FTimerHandle FallingCheckTimerHandle;

    /* 낙하 중이 아닌 상태가 이어진 시간 */
    float NotFallingTime = 0.f;

    /* 낙하가 시작될 때 끊을 행동 어빌리티의 태그 */
    FGameplayTagContainer InterruptAbilityTags;

    /* StartFalling을 했는지 */
    bool bFallingStarted = false;

    /* 서버의 원격 플레이어 : 이동 컴포넌트 알림 연결 */
    FDelegateHandle ServerReactionInputHandle;

    /* 서버의 원격 플레이어 : 시작을 기다리는 동안 "서버는 이미 낙하 시작을 알렸다"를 확인한 횟수 (알림이 오지 않는 경우의 안전장치) */
    int32 WaitingStartCheckCount = 0;
};
