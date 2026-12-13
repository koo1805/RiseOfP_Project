// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_SelfRevive.generated.h"

/**
 * 셀프 소생 Ability (기절한 본인이 스스로 일어나기)
 *
 * 입력 Input.Ability.SelfRevive로 발동한다. 이 입력은 기절 Ability(UROPGA_HealthDepleted)가
 * 기절 몽타주가 끝난 뒤(State.Downed.Settled)부터 조작 중인 클라이언트에 바인딩하는 전용 입력 설정에만 있다.
 *
 * 서버 전용(ServerOnly) : 클라이언트가 입력으로 발동하면 엔진이 서버에 발동을 요청하고, 서버가 태그 조건으로 검사한다.
 * 서버는 자기 ASC에 Event.Character.Revive를 보내고 끝난다 → 소생되는 쪽 Ability(UROPGA_Revived)가
 * 기절 취소·체력 회복·일어나는 몽타주를 처리한다 (동료가 살려 줄 때와 같은 경로).
 *
 * 비용 : 인게임 GameState의 공용 소생 게이지, 양은 협동 규칙 SelfReviveCost. 발동 전(CheckCost) 확인, 이벤트를 보내기 직전 차감.
 *        소생할 수 있는 단계(탐험·보스전)에서만 발동한다 (전멸 연출 중에는 막힘).
 */
UCLASS()
class RISEOFP_API UROPGA_SelfRevive : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_SelfRevive();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

    /* 소생 단계이고 공용 소생 게이지가 SelfReviveCost 이상인지 확인한다 (인게임 GameState가 없으면 실패) */
    virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
};
