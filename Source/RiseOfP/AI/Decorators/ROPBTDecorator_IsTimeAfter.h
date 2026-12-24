// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_IsTimeAfter.generated.h"

/**
 * 이름별 설정 시간 경과 검사. 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_IsTimeAfter : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_IsTimeAfter(const FObjectInitializer& ObjectInitializer);

private:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

private:
    UPROPERTY(EditAnywhere, Category = "Timer")
    FName TimerName;
};
