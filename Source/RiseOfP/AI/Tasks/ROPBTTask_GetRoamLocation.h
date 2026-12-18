// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_GetRoamLocation.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTTask_GetRoamLocation : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_GetRoamLocation(const FObjectInitializer& ObjectInitializer);

private:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

private:
    // 최소 이동 거리
    UPROPERTY(EditAnywhere, Category = "Roam", meta = (ClampMin = "0"))
    float MinRoamDistance = 150.f;

    // 최대 탐색 횟수
    UPROPERTY(EditAnywhere, Category = "Roam", meta = (ClampMin = "1"))
    int32 MaxAttempts = 5;
};
