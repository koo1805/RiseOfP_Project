// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_BossEntryBase.generated.h"

class AROPBossGate;
class UAbilityTask_PlayMontageAndWait;

/**
 * 보스방 입장 동작 Ability의 공통 부분 (추상)
 *
 * 서버 게임모드(AROPGMInGame)가 입장을 시작하며 보내는 이벤트로 발동한다. OptionalObject = 막(AROPBossGate).
 * 서버가 발동하고 그 플레이어의 클라이언트도 실행한다 (ServerInitiated. 본인 화면의 몽타주·자리 맞추기용).
 *  - UROPGA_BossEntryWalk   : 막에 상호작용한 플레이어. 막을 걸어서 통과한다
 *  - UROPGA_BossEntryFollow : 나머지 플레이어. 무릎 꿇고 기다리다 안쪽에서 일어난다
 *
 * 공통으로 하는 일
 *  - 실행 중 State.Reaction.BossEntry(행동 차단, 질주·가드 해제) + State.Movement.Immobile(입력 이동 정지, 몽타주 루트 모션은 적용)
 *  - 조작 중인 머신 : 시점 조작을 잠근다 (원작 상호작용 표의 _FixCamera_onInterAction)
 *  - 몽타주 재생(PlayEntryMontage) : 종료는 서버가 자기 몽타주 기준으로 한다
 *  - 서버 : 끝날 때 막에 알린다 (AROPBossGate::NotifyEntryFinished → 막의 이벤트를 받은 게임모드가 참가자에서 뺀다)
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_BossEntryBase : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_BossEntryBase();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

#pragma region [Member Functions]
protected:
    /* 입장 동작을 시작한다 (막이 확인되고 이동 정지·시점 잠금이 걸린 뒤. 서버와 조작 중인 클라이언트) */
    virtual void StartEntry(const FGameplayEventData& EventData) PURE_VIRTUAL(UROPGA_BossEntryBase::StartEntry, );

    /* 끝날 때 각자 넣은 것을 되돌린다 (막은 아직 유효하다. 서버와 조작 중인 클라이언트) */
    virtual void CleanupEntry() {}

    /* 몽타주를 재생한다. 서버만 몽타주가 끝날 때 Ability를 끝낸다. 몽타주가 없으면 서버가 바로 끝내고 nullptr.
       앞서 재생한 것이 있으면 그 몽타주의 끝·끊김은 더 이상 보지 않는다 (다음 몽타주로 넘어가도 Ability가 끝나지 않게).
       bLooping = 스스로 반복되는 몽타주(끝나지 않는다) : Ability가 끝나거나 다음 몽타주로 넘어갈 때 어느 머신에서든 멈춘다.
       아니면 끝까지 재생되는 몽타주 : 클라이언트는 발동이 지연만큼 늦으므로, 서버의 종료가 먼저 와도 끊기지 않게 멈추지 않는다 */
    UAbilityTask_PlayMontageAndWait* PlayEntryMontage(const FName& ActionName, bool bLooping = false);

    AROPBossGate* GetGate() const { return Gate.Get(); }

    bool IsServer() const;
    bool IsLocallyControlledAvatar() const;

private:
    /* 시점 조작 잠금 (조작 중인 머신에서만) */
    void SetLookInputLocked(bool bLocked);

    UFUNCTION()
    void OnEntryMontageFinished();

    UFUNCTION()
    void OnEntryMontageInterrupted();
#pragma endregion

#pragma region [Member Variables]
private:
    TWeakObjectPtr<AROPBossGate> Gate;

    /* 지금 재생 중인 몽타주 태스크 */
    UPROPERTY()
    TObjectPtr<UAbilityTask_PlayMontageAndWait> EntryMontageTask;

    /* 끝날 때 되돌릴 것 */
    bool bAddedImmobileTag = false;
    bool bLockedLookInput = false;

    /* 서버 : 몽타주가 끊겨서 끝났는지 (막에 취소로 알린다) */
    bool bEntryInterrupted = false;
#pragma endregion
};
