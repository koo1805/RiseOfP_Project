// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_TargetAllyCount.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_TargetAllyCount : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_TargetAllyCount(const FObjectInitializer& ObjectInitializer);

    // 조건 검사 함수. 
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

private:
    UPROPERTY(EditAnywhere)
    int32 AllyCount = 0;

    UPROPERTY(EditAnywhere)
    float CheckRadius = 300.f;
};
