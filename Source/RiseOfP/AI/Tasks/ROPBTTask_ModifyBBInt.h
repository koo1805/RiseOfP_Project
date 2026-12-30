// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Tasks/BTTask_BlackboardBase.h"
#include <AI/Defines/ROPAIStructs.h>
#include "ROPBTTask_ModifyBBInt.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTTask_ModifyBBInt : public UBTTask_BlackboardBase
{
	GENERATED_BODY()
public:
    UROPBTTask_ModifyBBInt(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const override;

private:
    /* 변경할 수치. 양수는 증가, 음수는 감소 */
    UPROPERTY(EditAnywhere, Category = "Blackboard")
    int32 Delta = 1;
};
