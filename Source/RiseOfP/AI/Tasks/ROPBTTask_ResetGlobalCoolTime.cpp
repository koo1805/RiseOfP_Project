// Fill out your copyright notice in the Description page of Project Settings.

#include "AI/Tasks/ROPBTTask_ResetGlobalCoolTime.h"
#include <AIController.h>
#include <GameFramework/Pawn.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPBTTask_ResetGlobalCoolTime::UROPBTTask_ResetGlobalCoolTime(
    const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("글로벌 쿨타임 초기화");
}

EBTNodeResult::Type UROPBTTask_ResetGlobalCoolTime::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return EBTNodeResult::Failed;
    }

    UROPMonsterSkillComponent* MonsterSkillComponent =
        UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);

    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    MonsterSkillComponent->ClearGlobalCooldown();

    return EBTNodeResult::Succeeded;
}