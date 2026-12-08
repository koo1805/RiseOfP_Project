// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include "ROPAbilitySet.generated.h"


/**
 * 플레이어, 몬스터등에 부여할 GameplayAbility 및 GameplayEffect를 정의하는 데이터 에셋.
 *
 * 캐릭터의 초기 Ability 구성과 GameplayEffect 설정을 데이터 기반으로 관리하며,
 * AbilitySystemComponent에서 해당 데이터를 참조하여 Ability 부여 및 Effect 적용에 사용한다.
 */

UCLASS()
class RISEOFP_API UROPAbilitySet : public UDataAsset
{
	GENERATED_BODY()
	
public:
    /* 부여될 Ability 정보 */
    UPROPERTY(EditDefaultsOnly, Category = "Abilities")
    TArray<FROPAbilityGrantInfo> GrantAbilities;

    /* 적용될 초기 GameplayEffect 정보 */
    UPROPERTY(EditDefaultsOnly, Category = "Effects")
    TArray<FROPApplyGameplayEffectInfo> GameplayEffects;

public:
    bool IsValid() const;
};
