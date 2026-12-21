// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_ChosenSkillInRange.h"
#include <AIController.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <AI/Defines/ROPAIConsts.h>
#include <BehaviorTree/BlackboardComponent.h>

UROPBTDecorator_ChosenSkillInRange::UROPBTDecorator_ChosenSkillInRange()
{
    NodeName = TEXT("선선택 스킬 사거리 검사");
}

bool UROPBTDecorator_ChosenSkillInRange::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const AAIController* AI = OwnerComp.GetAIOwner();
    const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
    const auto* Skills = Pawn ? Pawn->FindComponentByClass<UROPMonsterSkillComponent>() : nullptr;
    const UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
    const AActor* Target = BB ? Cast<AActor>(BB->GetValueAsObject(BBKey::TargetActorKey)) : nullptr;
    if (!Skills || !Skills->HasChosenSkillFor(Target))
    {
        return false;
    }

    return Skills->IsChosenSkillInRange(Target, bCheckMinDistance, bCheckMaxDistance, bCheckAngle) != bInvertMatch;
}

