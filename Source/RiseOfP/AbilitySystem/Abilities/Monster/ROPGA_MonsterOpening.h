// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_MonsterOpening.generated.h"

class UAnimMontage;
class UAbilityTask_PlayMontageAndWait;
class UAbilityTask_WaitGameplayEvent;

/**
 * 몬스터 등장(Opening) Ability (서버 전용)
 *
 * 발동 : AI(BT)가 Event.Ability.MonsterOpening 이벤트를 보낸다. MakeOpeningEventData로 만든 데이터에
 *        재생할 등장 몽타주(OptionalObject)와 현재 대상(Target, 없으면 비움)이 들어 있다.
 *
 * 진행 : 1. 등장 몽타주를 재생한다. 첫 섹션은 대기 자세(스스로 반복하는 섹션)로 만든다.
 *        2. Event.AI.Opening.Wake 이벤트를 기다린다. 발동할 때 이미 대상이 있었으면 기다리지 않는다.
 *        3. 깨어나면 WakeSectionName 섹션(기본 End, 일어나는 동작)으로 넘긴다. 섹션이 없으면 몽타주를 멈추고 끝낸다.
 *        4. 몽타주가 끝나면 정상 종료. 몽타주가 끊기거나 취소되면(사망 등) 취소로 끝난다.
 *
 * 깨우는 쪽 : 대상 선정 서비스(대상이 처음 생길 때), 이후 피격·소리·동료 경보 등도 같은 이벤트를 보내면 된다.
 *             대기 중이 아닐 때 온 이벤트는 아무 일도 하지 않는다.
 *
 * 끊김 : 사망·기절 = 체력 소진/사망 Ability가 Ability.Action을 취소해서 끝난다.
 *        피격 = 일어나는 동작 없이 바로 피격 반응으로 끊는다. 피격 반응이 몽타주를 재생하면 등장 몽타주가 끊겨(OnInterrupted) 취소로 끝나고,
 *        피격 반응이 Ability면 취소 태그에 Ability.Action(또는 Ability.Action.MonsterOpening)을 넣는다. 피격 때 Wake 이벤트는 보내지 않는다.
 *        취소로 끝나도 등장은 끝난 것으로 본다(다시 대기 자세로 돌아가지 않게 하는 것은 BT 쪽 책임).
 *
 * 실행 중에는 State.Opening이 붙는다. 몽타주는 어빌리티가 재생하므로 ASC가 클라이언트로 복제한다(섹션 점프 포함).
 */
UCLASS()
class RISEOFP_API UROPGA_MonsterOpening : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    /* 발동 이벤트 데이터 생성 (BT 등). Montage = 등장 몽타주, Target = 이미 대상이 있으면 그 대상 (있으면 바로 깨어난다) */
    static FGameplayEventData MakeOpeningEventData(UAnimMontage* Montage, AActor* Target);

public:
    UROPGA_MonsterOpening();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* 대기 → 일어나기 섹션으로 넘긴다 (한 번만) */
    void Wake();

    UFUNCTION()
    void OnWakeEventReceived(FGameplayEventData Payload);

    UFUNCTION()
    void OnMontageFinished();

    UFUNCTION()
    void OnMontageCancelled();

private:
    /* 깨어날 때 넘어갈 몽타주 섹션 (일어나는 동작). 반복하지 않는 섹션이어야 몽타주가 끝난다 */
    UPROPERTY(EditDefaultsOnly, Category = "Opening")
    FName WakeSectionName = TEXT("End");

    /* 재생 중인 등장 몽타주 */
    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> OpeningMontage;

    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_PlayMontageAndWait> MontageTask;

    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_WaitGameplayEvent> WakeEventTask;

    /* 이미 깨어났는지 (InstancedPerActor라 EndAbility에서 되돌린다) */
    bool bWoken = false;
};
