// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_CanAttack.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BehaviorTreeTypes.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>


UROPBTDecorator_CanAttack::UROPBTDecorator_CanAttack(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bNotifyTick = true;
    bTickIntervals = true;
    FlowAbortMode = EBTFlowAbortMode::LowerPriority;
    NodeName = TEXT("공격 가능한지 확인.");
    ListTag = ROPGameplayTags::Monster_SkillList_Normal;
}

bool UROPBTDecorator_CanAttack::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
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

    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    AActor* TargetActor = Cast<AActor>(BBComp ? BBComp->GetValueAsObject(BBKey::TargetActorKey) : nullptr);
    if (!TargetActor)
    {
        return false;
    }

    // 글로벌 쿨타임 관여 체크
    if (bIsCheckGlobalCooltime && !MonsterSkillComponent->IsSkillGlobalReady())
    {
        return false;
    }

    FROPSkillUseOptions Options;
    Options.bCheckGlobalCooldown = bIsCheckGlobalCooltime;

    // 선선택 모드에서는 선택한 스킬만 검사한다.
    if (bCheckChosenSkill)
    {
        const FROPSkillCandidate* Chosen = MonsterSkillComponent->GetChosenSkill();
        return Chosen && MonsterSkillComponent->CanUseSkill(Chosen, TargetActor, 0.f, 0.f, Options);
    }

    // 몬스터 스킬 세트의 목록에 지금 쓸 수 있는 스킬이 하나라도 있으면 true
    return MonsterSkillComponent->HasUsableSkillInList(ListTag, TargetActor, Options);
}

void UROPBTDecorator_CanAttack::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    // 다음 검사는 0.2초 뒤
    SetNextTickTime(NodeMemory, 0.2f);

    // CalculateRawConditionValue 재검사 시작
    ConditionalFlowAbort(
        OwnerComp,
        EBTDecoratorAbortRequest::ConditionResultChanged
    );
}
