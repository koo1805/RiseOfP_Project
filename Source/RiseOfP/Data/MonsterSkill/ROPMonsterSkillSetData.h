// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include <AI/Defines/ROPAIStructs.h>
#include "ROPMonsterSkillSetData.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPMonsterSkillSetData : public UDataAsset
{
	GENERATED_BODY()
public:
    /* 특정 공격 후보 (위에서부터의 순서는 의미 없음, 가중치로 뽑는다) */
    UPROPERTY(EditAnywhere, Category = "Skill")
    TArray<FROPSkillCandidate> SpecialCandidates;

    /* 일반 공격 후보 (위에서부터의 순서는 의미 없음, 가중치로 뽑는다) */
    UPROPERTY(EditAnywhere, Category = "Skill")
    TArray<FROPSkillCandidate> NormalCandidates;
};
