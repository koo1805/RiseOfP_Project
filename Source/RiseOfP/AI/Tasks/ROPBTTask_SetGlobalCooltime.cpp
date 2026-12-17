// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBTTask_SetGlobalCooltime.h"
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GameFramework/Character.h>
#include <AIController.h>

UROPBTTask_SetGlobalCooltime::UROPBTTask_SetGlobalCooltime(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("글로벌 쿨타임 설정");
}

EBTNodeResult::Type UROPBTTask_SetGlobalCooltime::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return EBTNodeResult::Failed;
    }

    // 몬스터 스킬 컴포넌트에서 글로벌 쿨타임 설정한다. 
    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    // 이미 걸린 글로벌쿨타임의 남은 시간이 더 길면 컴포넌트가 그대로 둔다 (규칙은 컴포넌트 한 곳에). 
    MonsterSkillComponent->SetGlobalCooldown(Min, Max);

    return EBTNodeResult::Succeeded;
}
