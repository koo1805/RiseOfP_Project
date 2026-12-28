// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_BossPhaseReset.generated.h"

class AROPGSInGame;
class USceneComponent;

/**
 * 보스 페이즈 전환 때 플레이어를 정해진 자리에 다시 세우는 Ability
 *
 * 서버 게임모드(AROPGMInGame)가 보스를 바꾸는 순간(화면이 검다) 플레이어마다 이벤트로 발동한다.
 *  - 이벤트 : Event.Character.BossPhaseReset,  OptionalObject = 설 자리 컴포넌트 (보스방 막의 자리. 맵에 놓인 액터의 컴포넌트라 클라이언트에서도 같은 것을 가리킨다)
 *  - 서버가 발동하고 그 플레이어의 클라이언트도 실행한다 (ServerInitiated)
 *
 * 하는 일 (서버와 조작 중인 클라이언트 각자)
 *  - 하던 행동(Ability.Action)을 끊고, 실행 중에는 행동을 막는다
 *  - 실행 중 State.Reaction.BossPhaseReset + State.Movement.Immobile (입력 이동 정지)
 *  - 속도를 0으로 하고 자리로 옮긴다 (자리는 바닥 높이 → 캡슐 절반 높이만큼 올린다). 조작 중인 머신은 시점도 그 방향으로 돌리고 시점 조작을 잠근다
 *  - 쓰러진 플레이어에게도 발동한다 (자리만 옮겨지고 쓰러진 상태는 그대로)
 *
 * 끝나는 때 : 서버가 GameState의 페이즈 전환 암전이 꺼진 것을 보고 끝낸다 (→ 클라이언트로 전달. 화면이 밝아지며 움직일 수 있다).
 *            발동했을 때 이미 꺼져 있으면 옮긴 직후 끝낸다. 암전이 꺼지지 않는 경우에 대비해 MaxDuration 뒤에는 스스로 끝낸다.
 */
UCLASS()
class RISEOFP_API UROPGA_BossPhaseReset : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_BossPhaseReset();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

#pragma region [Member Functions]
private:
    /* 자리로 옮긴다 (조작 중인 머신은 시점도) */
    void MoveToResetPoint(const USceneComponent* ResetPoint);

    /* 시점 조작 잠금 (조작 중인 머신에서만) */
    void SetLookInputLocked(bool bLocked);

    /* 서버 : 암전이 꺼지면 끝낸다 */
    void HandleBossPhaseBlackoutChanged(bool bBlackout);

    /* 서버 : 너무 오래 걸리면 끝낸다 */
    void HandleMaxDurationElapsed();

    void FinishReset();

    bool IsLocallyControlledAvatar() const;
#pragma endregion

#pragma region [Member Variables]
private:
    TWeakObjectPtr<AROPGSInGame> BoundGameState;
    FDelegateHandle BlackoutChangedHandle;
    FTimerHandle MaxDurationTimerHandle;

    /* 끝날 때 되돌릴 것 */
    bool bAddedImmobileTag = false;
    bool bLockedLookInput = false;

protected:
    /* 서버 : 암전이 꺼지지 않아도 이 시간이 지나면 끝낸다 (초). 이동이 잠긴 채 남지 않게 하는 안전장치 */
    UPROPERTY(EditDefaultsOnly, Category = "BossPhaseReset", meta = (ClampMin = "0.1"))
    float MaxDuration = 5.f;
#pragma endregion
};
