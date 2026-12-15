// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_IsBlocked.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_IsBlocked : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_IsBlocked(const FObjectInitializer& ObjectInitializer);

    // 조건 검사 함수. 
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

    // 반복 실행. 
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
