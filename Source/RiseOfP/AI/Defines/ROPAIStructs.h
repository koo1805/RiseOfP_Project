// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPAIStructs.generated.h"

class UAnimMontage;
class UROPMonsterSkillData;

/** Use Skill 후보 하나 (원작 BTask_SetSkillList의 항목). 사용 거리·각도·쿨타임은 스킬 데이터에 있다 */
USTRUCT(BlueprintType)
struct FROPSkillCandidate
{
    GENERATED_BODY()

    /* 스킬 데이터 (/Game/Data/MonsterSkill/<액션 그룹>/DA_Skill_<원작 스킬 코드>) */
    UPROPERTY(EditAnywhere, Category = "Skill")
    TObjectPtr<UROPMonsterSkillData> Skill;

    /* 뽑힐 가중치 (원작 SetSkillList의 비율, 예: 40 / 40 / 20) */
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (ClampMin = "0"))
    float Weight = 1.f;
};
