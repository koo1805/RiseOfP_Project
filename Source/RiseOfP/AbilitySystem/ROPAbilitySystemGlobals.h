// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystemGlobals.h>
#include "ROPAbilitySystemGlobals.generated.h"

/*
 * GAS 전역 설정 클래스 (Project Settings > Gameplay Abilities Settings > Ability System Globals Class 에 지정)
 * 하는 일은 하나 : 이펙트 컨텍스트를 프로젝트 전용 타입(FROPGameplayEffectContext)으로 만들게 한다.
 */
UCLASS()
class RISEOFP_API UROPAbilitySystemGlobals : public UAbilitySystemGlobals
{
    GENERATED_BODY()

public:
    virtual FGameplayEffectContext* AllocGameplayEffectContext() const override;
};
