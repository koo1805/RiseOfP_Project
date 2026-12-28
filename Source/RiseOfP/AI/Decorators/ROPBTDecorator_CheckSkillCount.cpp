// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBTDecorator_CheckSkillCount.h"
#include <AIController.h>
#include <BehaviorTree/BehaviorTreeComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTDecorator_CheckSkillCount::UROPBTDecorator_CheckSkillCount(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Check Skill Count");
}

bool UROPBTDecorator_CheckSkillCount::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;

    const UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return false;
    }

    /* 읽기만 한다 (되돌리는 것은 Reset Skill Count 태스크) */
    // UE_LOG(LogROPCharacter, Log, TEXT("1218Test[%s]: 스킬카운트: %d"), *GetNameSafe(Monster), MonsterSkillComponent->GetSkillUseCount());
    return MonsterSkillComponent->GetSkillUseCount() >= IntValue;
}

FString UROPBTDecorator_CheckSkillCount::GetStaticDescription() const
{
    return FString::Printf(TEXT("%s\nSkill use count >= %d"), *Super::GetStaticDescription(), IntValue);
}
