// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_CheckRandom.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_CheckRandom : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_CheckRandom(const FObjectInitializer& ObjectInitializer);

    // 조건 검사 함수. 
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

private:
    UPROPERTY(EditAnywhere, Category = "Random")
    int Percent = 100;
};
