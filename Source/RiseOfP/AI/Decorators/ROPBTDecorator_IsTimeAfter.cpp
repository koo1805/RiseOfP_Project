// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_IsTimeAfter.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTDecorator_IsTimeAfter::UROPBTDecorator_IsTimeAfter(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("타이머 만료 여부.");
}

bool UROPBTDecorator_IsTimeAfter::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return false;
    }

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return false;
    }

    if (TimerName.IsNone())
    {
        return false;
    }

    return MonsterSkillComponent->IsTimerElapsed(TimerName);
}
