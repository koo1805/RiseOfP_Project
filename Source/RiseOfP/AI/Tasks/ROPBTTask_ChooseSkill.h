// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include <AI/Defines/ROPAIStructs.h>
#include "ROPBTTask_ChooseSkill.generated.h"

/**
 * 최초 선택은 유지하고 거리 또는 각도 검사를 켜면 조건에 맞는 후보를 다시 추첨한다.
 * 추후 거리/각도 조건이 맞다면 해당 스킬을 UseSkill로 발동시킨다. 
 */
UCLASS()
class RISEOFP_API UROPBTTask_ChooseSkill : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_ChooseSkill(const FObjectInitializer& ObjectInitializer);

private:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (Categories = "Monster.SkillList"))
    FGameplayTag ListTag;

    UPROPERTY(EditAnywhere, Category = "Skill")
    bool bCheckRange = false;

    UPROPERTY(EditAnywhere, Category = "Skill")
    bool bCheckAngle = false;

    /* 쿨타임을 확인할지 / 쓰면 걸지 (원작 BTask_UseSkill의 플래그 4개). 기본은 전부 켜짐.
   예 : 전역 쿨타임과 상관없이 쓰는 돌진 = 전역 쿨타임 확인·걸기 끔 */
    UPROPERTY(EditAnywhere, Category = "Skill")
    FROPSkillUseOptions CooldownOptions;
};
