// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_ChooseSkill.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTTask_ChooseSkill::UROPBTTask_ChooseSkill(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("사거리 만족 전 스킬 선 선택");
    ListTag = ROPGameplayTags::Monster_SkillList_Normal;
}

EBTNodeResult::Type UROPBTTask_ChooseSkill::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return EBTNodeResult::Failed;
    }

    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!MonsterSkillComponent)
    {
        return EBTNodeResult::Failed;
    }

    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();

    AActor* TargetActor = Cast<AActor>(
        BBComp ? BBComp->GetValueAsObject(BBKey::TargetActorKey) : nullptr);

    if (!TargetActor)
    {
        return EBTNodeResult::Failed;
    }

    if (!MonsterSkillComponent->ChooseSkill(
        ListTag, TargetActor, CooldownOptions, bCheckRange, bCheckAngle))
    {
        return EBTNodeResult::Failed;
    }

    return EBTNodeResult::Succeeded;
}
