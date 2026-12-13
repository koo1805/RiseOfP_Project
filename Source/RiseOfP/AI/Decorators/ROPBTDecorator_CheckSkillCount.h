// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Decorators/BTDecorator_BlackboardBase.h"
#include "ROPBTDecorator_CheckSkillCount.generated.h"

/**
 * 스킬 카운트 확인 후 리셋. 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_CheckSkillCount : public UBTDecorator_BlackboardBase
{
	GENERATED_BODY()
public:
    UROPBTDecorator_CheckSkillCount(const FObjectInitializer& ObjectInitializer);

    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

private:
    UPROPERTY(EditAnywhere, Category = "Value")
    int IntValue = 0;
};
