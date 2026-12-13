// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_SetGlobalCooltime.h"
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GameFramework/Character.h>
#include <AIController.h>

UROPBTTask_SetGlobalCooltime::UROPBTTask_SetGlobalCooltime(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("글쿨 설정");
}

EBTNodeResult::Type UROPBTTask_SetGlobalCooltime::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    // 몬스터 스킬 컴포넌트에서 글쿨 설정한다. 
    // 현재 글쿨 상태를 확인한 후에 설정. 
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return EBTNodeResult::Failed;
    }

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    // 현재 글로벌 사용 중이 아닐 때만 설정. 
    if (MonsterSkillComponent->IsSkillGlobalReady())
    {
        MonsterSkillComponent->SetGlobalCooldown(Min, Max);
    }

    return EBTNodeResult::Succeeded;
}
