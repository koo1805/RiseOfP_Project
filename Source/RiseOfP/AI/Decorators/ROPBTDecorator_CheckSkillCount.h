// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_CheckSkillCount.generated.h"

/**
 * 스킬을 IntValue번 이상 썼는지 (몬스터 스킬 컴포넌트의 사용 횟수)
 *
 * 횟수를 읽기만 한다. 0으로 되돌리는 것은 Reset Skill Count 태스크(UROPBTTask_ResetSkillCount)가 한다.
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_CheckSkillCount : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_CheckSkillCount(const FObjectInitializer& ObjectInitializer);

protected:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;
    virtual FString GetStaticDescription() const override;

private:
    UPROPERTY(EditAnywhere, Category = "Value")
    int IntValue = 0;
};
