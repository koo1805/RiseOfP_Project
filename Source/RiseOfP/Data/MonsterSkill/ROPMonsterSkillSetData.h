// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include <GameplayTagContainer.h>
#include <AI/Defines/ROPAIStructs.h>
#include "ROPMonsterSkillSetData.generated.h"

class UROPMonsterSkillData;

/**
 * 몬스터 한 종류의 스킬 세트 (원작 NPCInfo의 스킬 목록 + 전투 트리의 SetSkillList).
 *
 *  - Lists            : 목록 이름(태그) → 가중치 후보 목록. 예: Monster.SkillList.Normal / .Special
 *  - AdditionalSkills : 목록에는 없지만 이 몬스터가 쓰는 스킬 (BT 지정 스킬, 콤보 연결로만 나오는 스킬)
 *
 * 몬스터 BP(AROPMonsterBase::SkillSet)에 지정하면 몬스터 스킬 컴포넌트가
 * Lists의 모든 스킬 + AdditionalSkills로 스킬 테이블을 만든다 (초기 쿨타임 대상).
 */
UCLASS()
class RISEOFP_API UROPMonsterSkillSetData : public UDataAsset
{
	GENERATED_BODY()

public:
    /* 이름(태그)으로 후보 목록 찾기. 없으면 nullptr */
    const TArray<FROPSkillCandidate>* FindList(const FGameplayTag& ListTag) const;

    /* 이 세트의 모든 스킬 (Lists + AdditionalSkills, 중복 제거) */
    void GetAllSkills(TArray<const UROPMonsterSkillData*>& OutSkills) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

public:
    /* 목록 이름(태그) → 후보 목록 */
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (Categories = "Monster.SkillList", ForceInlineRow))
    TMap<FGameplayTag, FROPSkillCandidateList> Lists;

    /* 목록에는 없지만 이 몬스터가 쓰는 스킬 (BT 지정 스킬, 콤보 연결로만 나오는 스킬).
       스킬 테이블에 미리 넣어 초기 쿨타임을 받게 한다 */
    UPROPERTY(EditAnywhere, Category = "Skill")
    TArray<TObjectPtr<UROPMonsterSkillData>> AdditionalSkills;
};
