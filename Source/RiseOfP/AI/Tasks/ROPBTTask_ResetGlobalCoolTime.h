// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_ResetGlobalCoolTime.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTTask_ResetGlobalCoolTime : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_ResetGlobalCoolTime(const FObjectInitializer& ObjectInitializer);

    virtual EBTNodeResult::Type ExecuteTask(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory) override;
};
