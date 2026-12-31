// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Player/ROPGA_TravelMotionBase.h>
#include "ROPGA_TravelArrival.generated.h"

/**
 * 맵에 도착한 연출 : 앉은 채로 나타나 일어선다 (원작 MT_Teleport_End)
 *
 * 캐릭터는 숨긴 채로 스폰돼 있고, 그 플레이어의 로딩 화면이 닫히면 컨트롤러가 Event.Character.Travel.Arrive로 발동시킨다
 * (순서는 AROPPlayerController의 [Travel Arrival] 구역).
 */
UCLASS()
class RISEOFP_API UROPGA_TravelArrival : public UROPGA_TravelMotionBase
{
    GENERATED_BODY()

public:
    UROPGA_TravelArrival();

private:
    virtual void OnMotionStarted() override;
    virtual void OnMotionFinished() override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    void HandleShowTime();

private:
    /* 몽타주를 시작한 뒤 캐릭터가 보이는 시각(초). 앉은 자세가 다른 플레이어 화면에 도착한 뒤에 보이게 조금 늦춘다 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel", meta = (ClampMin = "0.01"))
    float ShowDelay = 0.4f;

    FTimerHandle ShowTimerHandle;
};
