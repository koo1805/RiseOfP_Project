// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "ROPBTDecorator_CheckHealthRatio.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_CheckHealthRatio : public UBTDecorator_BlackboardBase
{
	GENERATED_BODY()
public:
    UROPBTDecorator_CheckHealthRatio(
        const FObjectInitializer& ObjectInitializer);

protected:
    virtual bool CalculateRawConditionValue(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory) const override;

private:
    /* 체력 비율이 설정값 이하인지 검사 */
    UPROPERTY(EditAnywhere, Category = "Health",
        meta = (ClampMin = "0", ClampMax = "100"))
    float HealthPercent = 40.f;
};
