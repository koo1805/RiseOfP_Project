// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_IsGlobalCooltime.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_IsGlobalCooltime : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_IsGlobalCooltime();

    // 조건 검사 함수
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
};
