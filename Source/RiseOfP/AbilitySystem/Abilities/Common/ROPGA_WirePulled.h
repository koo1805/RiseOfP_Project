// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_WirePulled.generated.h"

class ACharacter;
class AROPLegionArm_PuppetString;

/**
 * 퍼펫 스트링에 맞아 끌려오는 Ability (원작 BP_Action_Wire_Pulling). 끌려오는 몬스터가 가진다 (서버 전용)
 *
 * 발동 : 갈고리가 닿았을 때 서버의 UROPGA_PuppetString이 Event.Character.WirePulled를 보낸다.
 *  1. 휘청이는 몽타주를 재생하고 PullDelay 동안 버틴다
 *  2. PullDuration 동안 당긴 캐릭터 앞(PullEndDistance)으로 이동한다. 벽에 막히면 거기서 멈춘다
 *  3. 몽타주가 끝나면 끝난다
 * 실행 중에는 State.Reaction.Hit.WirePulled가 붙어 있어 AI가 피격 중과 똑같이 멈추고, 다른 사람이 겹쳐 끌어갈 수 없다.
 *
 * 몽타주(액션 그룹의 PulledActionName)는 루트 모션이 꺼진 애니메이션이어야 한다.
 * 루트 모션이 있으면 엔진이 애니메이션의 이동만 쓰고 끌어오는 이동(Root Motion Source)은 무시한다.
 */
UCLASS()
class RISEOFP_API UROPGA_WirePulled : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_WirePulled();

protected:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
    /* 당긴 캐릭터 앞으로 이동을 시작한다 */
    UFUNCTION()
    void StartPull();

    /* 몽타주가 끝났거나 끊겼다 (사망, 다른 피격 동작 등) */
    UFUNCTION()
    void OnMontageEnded();

protected:
    /* 끌려오는 동안 재생할 동작 이름 (액션 그룹의 ActionMontages 키) */
    UPROPERTY(EditDefaultsOnly, Category = "WirePulled")
    FName PulledActionName = TEXT("Wire_Pulled");

private:
    TWeakObjectPtr<const ACharacter> Puller;
    TWeakObjectPtr<const AROPLegionArm_PuppetString> PullingArm;
};
