// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_ResetChosenSkill.generated.h"

/**
 * 선선택 스킬 초기화. 
 */
UCLASS()
class RISEOFP_API UROPBTTask_ResetChosenSkill : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_ResetChosenSkill();

private:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
