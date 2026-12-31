// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Player/ROPGA_TravelMotionBase.h>
#include "ROPGA_TravelDeparture.generated.h"

class UROPCameraModifier_PostProcess;

/**
 * 맵을 떠나는 연출 : 무릎 꿇고 앉으며 사라진다 (원작 MT_Teleport_Start)
 *
 * 게임모드가 Event.Character.Travel.Depart로 전원에게 발동시키고, 연출 시간 뒤에 맵을 옮긴다.
 * 몽타주가 끝나도 끝나지 않는다 : 사라진 채로 맵이 바뀌어야 이동 직전에 선 자세가 보이지 않는다.
 * 맵이 바뀌지 않으면(이동 실패) MaxDuration 뒤에 스스로 끝나 캐릭터를 되돌린다.
 */
UCLASS()
class RISEOFP_API UROPGA_TravelDeparture : public UROPGA_TravelMotionBase
{
    GENERATED_BODY()

public:
    UROPGA_TravelDeparture();

private:
    virtual void OnMotionStarted() override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    void HandleHideTime();

    /* 조작 중인 화면에만 화면 효과를 켠다 */
    void HandleScreenEffectTime();

private:
    /* 시작한 뒤 캐릭터가 사라지는 시각(초). 원작 몸 디졸브가 끝나는 2.2초 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel", meta = (ClampMin = "0.01"))
    float HideDelay = 2.2f;

    /* 맵이 바뀌지 않을 때 스스로 끝나는 시각(초) */
    UPROPERTY(EditDefaultsOnly, Category = "Travel", meta = (ClampMin = "1.0"))
    float MaxDuration = 10.f;

    /* 떠나는 동안 화면에 덮는 효과. 비우면 없다 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    TSubclassOf<UROPCameraModifier_PostProcess> ScreenEffectClass;

    /* 화면 효과가 시작되는 시각(초). 원작이 Teleport_start 시퀀스를 재생하는 시각 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel", meta = (ClampMin = "0.01"))
    float ScreenEffectDelay = 0.812f;

    TWeakObjectPtr<UROPCameraModifier_PostProcess> ScreenEffect;

    FTimerHandle HideTimerHandle;
    FTimerHandle ScreenEffectTimerHandle;
    FTimerHandle MaxDurationTimerHandle;
};
