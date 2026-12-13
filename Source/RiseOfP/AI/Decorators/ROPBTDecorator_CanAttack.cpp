// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_CanAttack.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BehaviorTreeTypes.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <Character/Components/ROPMonsterSkillComponent.h>


UROPBTDecorator_CanAttack::UROPBTDecorator_CanAttack(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    bNotifyTick = true;
    bTickIntervals = true;
    FlowAbortMode = EBTFlowAbortMode::LowerPriority;
    NodeName = TEXT("공격 가능한지 확인.");
}

bool UROPBTDecorator_CanAttack::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    // 후보 모음 가져오기
    if (!SkillsData)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("설정된 스킬 데이터가 없음!"));
        return false;
    }

    const TArray<FROPSkillCandidate>& Skills = 
        CandidateType == EROPSkillCandidate::Normal 
        ? SkillsData->NormalCandidates : SkillsData->SpecialCandidates;

    if (Skills.IsEmpty())
    {
        return false;
    }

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

    // 글쿨 관여 체크
    if (bIsCheckGlobalCooltime && !MonsterSkillComponent->IsSkillGlobalReady())
    {
        return false;
    }

    // 반복문으로 현재 스킬을 사용할 수 있는지 확인. 
    // 하나라도 true라면 true를 반환한다. 
    for (const FROPSkillCandidate& Candidate : Skills)
    {
        // 스킬 검사: 하나라도 통과면 true 반환. 
        if (MonsterSkillComponent->CanUseSkill(&Candidate, TargetActor))
        {
            return true;
        }
    }

    // 통과하지 못했다면 false
    return false;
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
