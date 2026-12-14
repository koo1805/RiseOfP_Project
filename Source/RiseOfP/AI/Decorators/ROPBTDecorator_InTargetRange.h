// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_InTargetRange.generated.h"

/**
 * 현재 몬스터의 반경 안에 타깃이 들어와있는지 확인한다. 
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_InTargetRange : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_InTargetRange(const FObjectInitializer& ObjectInitializer);

    // 조건 검사 함수. 
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

private:
    /* 최소 거리 */
    UPROPERTY(EditAnywhere, Category = "Distance")
    float DistanceMin = 0.0f;

    /* 최대 거리 */
    UPROPERTY(EditAnywhere, Category = "Distance")
    float DistanceMax = 0.0f;

    /* 최소 각도 */
    UPROPERTY(EditAnywhere, Category = "Angle")
    float AngleMin = 0.0f;

    /* 최대 각도 */
    UPROPERTY(EditAnywhere, Category = "Angle")
    float AngleMax = 0.0f;
};
