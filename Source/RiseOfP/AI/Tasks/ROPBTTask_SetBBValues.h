// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include <AI/Defines/ROPAIStructs.h>
#include "ROPBTTask_SetBBValues.generated.h"

/**
 * 블랙보드의 변수를 여러 개 설정
 */

UCLASS()
class RISEOFP_API UROPBTTask_SetBBValues : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_SetBBValues(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

    /* 블랙보드 값 초기화 */
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
private:
    // 설정할 블랙보드 가져오기
    UPROPERTY(EditAnywhere, Category = "Blackboard")
    TArray<FROPBlackboardValue> BBValues;
};
