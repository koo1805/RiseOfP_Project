// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_RemoveGameplayTag.h"
#include <AIController.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPBTTask_RemoveGameplayTag::UROPBTTask_RemoveGameplayTag(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("상태 태그 제거");
}

EBTNodeResult::Type UROPBTTask_RemoveGameplayTag::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    UROPMonsterSkillComponent* SkillComp =
        UROPGameplayFunctionLibrary::GetMonsterSkillComponent(OwnerComp.GetAIOwner());

    return SkillComp && SkillComp->RemoveMonsterStateTag(GameplayTag)
        ? EBTNodeResult::Succeeded
        : EBTNodeResult::Failed;
}

FString UROPBTTask_RemoveGameplayTag::GetStaticDescription() const
{
    return FString::Printf(TEXT("%s\nRemove : %s"),
        *Super::GetStaticDescription(),
        *GameplayTag.ToString());
}