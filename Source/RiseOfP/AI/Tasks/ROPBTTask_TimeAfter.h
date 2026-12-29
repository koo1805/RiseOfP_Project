// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include <AI/Defines/ROPAIStructs.h>
#include <AI/Defines/ROPAIEnums.h>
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
    /* 타이머 세팅 vs 타이머 초기화 */
    UPROPERTY(EditAnywhere, Category = "Timer")
    EROPTimerFunctionType TimerFunctionType = EROPTimerFunctionType::Start;

    UPROPERTY(EditAnywhere, Category = "Timer")
    TArray<FROPTimerSetting> Timers;
};
