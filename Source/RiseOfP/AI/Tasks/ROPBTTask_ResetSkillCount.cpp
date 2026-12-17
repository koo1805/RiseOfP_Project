// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_ResetSkillCount.h"
#include <AIController.h>
#include <BehaviorTree/BehaviorTreeComponent.h>

#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPBTTask_ResetSkillCount::UROPBTTask_ResetSkillCount(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Reset Skill Count");
}

EBTNodeResult::Type UROPBTTask_ResetSkillCount::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    MonsterSkillComponent->ResetSkillUseCount();
    return EBTNodeResult::Succeeded;
}
