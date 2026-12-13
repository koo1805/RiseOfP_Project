// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_SetGlobalCooltime.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTTask_SetGlobalCooltime : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_SetGlobalCooltime(const FObjectInitializer& ObjectInitializer);

    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
private:
    UPROPERTY(EditAnywhere, Category = "GlobalCooltime")
    float Min = 0.0f;

    UPROPERTY(EditAnywhere, Category = "GlobalCooltime")
    float Max = 0.0f;
};
