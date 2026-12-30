// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_TimeAfter.generated.h"

/**
 * 이름별 타이머 시작 및 초기화. 
 */
UCLASS()
class RISEOFP_API UROPBTTask_TimeAfter : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_TimeAfter(const FObjectInitializer& ObjectInitializer);

private:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
    UPROPERTY(EditAnywhere, Category = "Timer")
    FName TimerName;

    UPROPERTY(EditAnywhere, Category = "Timer")
    float MinTime;

    UPROPERTY(EditAnywhere, Category = "Timer")
    float MaxTime;
};
