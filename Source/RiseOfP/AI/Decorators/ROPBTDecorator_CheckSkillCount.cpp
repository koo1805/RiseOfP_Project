// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_CheckSkillCount.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTDecorator_CheckSkillCount::UROPBTDecorator_CheckSkillCount(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    BlackboardKey.SelectedKeyName = BBKey::SkillCountKey;
}

bool UROPBTDecorator_CheckSkillCount::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const AAIController* AIController = Cast<AAIController>(OwnerComp.GetAIOwner());
    const APawn* OwnerPawn = AIController ? AIController->GetPawn() : nullptr;
    UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();
    if (!OwnerPawn || !BlackboardComp)
    {
        return false;
    }

    // 스킬 카운트가 IntValue 이상이면 스킬 카운트를 리셋하고, true를 반환한다. 
    int32 SkillCount = BlackboardComp->GetValueAsInt(BlackboardKey.SelectedKeyName);
    if(SkillCount >= IntValue)
    {
        BlackboardComp->SetValueAsInt(BlackboardKey.SelectedKeyName, 0);
        return true;
    }

    return false;
}
