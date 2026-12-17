// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_ResetSkillCount.generated.h"

/**
 * 스킬 사용 횟수를 0으로 되돌린다 (몬스터 스킬 컴포넌트, 서버)
 *
 * CheckSkillCount 데코레이터("N번 이상 썼는지")가 붙은 쉬는 갈래의 맨 앞에 둔다.
 * 데코레이터는 횟수를 읽기만 하고, 되돌리는 것은 이 태스크가 한다. 항상 성공.
 */
UCLASS(DisplayName = "Reset Skill Count (ROP)")
class RISEOFP_API UROPBTTask_ResetSkillCount : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_ResetSkillCount(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
};
