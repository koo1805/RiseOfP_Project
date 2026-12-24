// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_AddGameplayTag.h"
#include <AIController.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPBTTask_AddGameplayTag::UROPBTTask_AddGameplayTag(
    const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("상태 태그 추가");
}

EBTNodeResult::Type UROPBTTask_AddGameplayTag::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    UROPMonsterSkillComponent* SkillComp =
        UROPGameplayFunctionLibrary::GetMonsterSkillComponent(OwnerComp.GetAIOwner());

    return SkillComp && SkillComp->AddMonsterStateTag(GameplayTag)
        ? EBTNodeResult::Succeeded
        : EBTNodeResult::Failed;
}

FString UROPBTTask_AddGameplayTag::GetStaticDescription() const
{
    return FString::Printf(TEXT("%s\nAdd : %s"),
        *Super::GetStaticDescription(),
        *GameplayTag.ToString());
}