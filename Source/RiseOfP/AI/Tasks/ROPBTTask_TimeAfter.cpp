// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_TimeAfter.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTTask_TimeAfter::UROPBTTask_TimeAfter(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("타이머 세팅.");
}

EBTNodeResult::Type UROPBTTask_TimeAfter::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    // 몬스터 스킬 컴포넌트에서 해당 이름의 타이머를 시작한다. 
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return EBTNodeResult::Failed;
    }

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    if (TimerName.IsNone())
    {
        return EBTNodeResult::Failed;
    }
    if (MinTime <= 0 || MaxTime <= 0)
    {
        return EBTNodeResult::Failed;
    }

    // 타이머 시작. 
    MonsterSkillComponent->StartTimer(TimerName, MinTime, MaxTime);

    return EBTNodeResult::Succeeded;
}
