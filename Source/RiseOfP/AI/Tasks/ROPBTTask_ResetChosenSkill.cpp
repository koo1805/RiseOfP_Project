// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_ResetChosenSkill.h"
#include <AIController.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTTask_ResetChosenSkill::UROPBTTask_ResetChosenSkill()
{
    NodeName = TEXT("선선택 스킬 초기화");
}

EBTNodeResult::Type UROPBTTask_ResetChosenSkill::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    const AAIController* AI = OwnerComp.GetAIOwner();
    APawn* Pawn = AI ? AI->GetPawn() : nullptr;
    UROPMonsterSkillComponent* Skills = Pawn ? Pawn->FindComponentByClass<UROPMonsterSkillComponent>() : nullptr;
    if (!Skills)
    {
        return EBTNodeResult::Failed;
    }

    Skills->ClearChosenSkill();
    return EBTNodeResult::Succeeded;
}

