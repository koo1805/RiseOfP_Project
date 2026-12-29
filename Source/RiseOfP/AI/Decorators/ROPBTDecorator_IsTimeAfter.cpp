// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_IsTimeAfter.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BehaviorTreeComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <AI/Tasks/ROPBTTask_MoveToWithMontage.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTDecorator_IsTimeAfter::UROPBTDecorator_IsTimeAfter(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("타이머 만료 여부.");

    bNotifyTick = true;
    bTickIntervals = true;
}

bool UROPBTDecorator_IsTimeAfter::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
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

    if (TimerName.IsNone())
    {
        return false;
    }

    return MonsterSkillComponent->IsTimerElapsed(TimerName);
}

void UROPBTDecorator_IsTimeAfter::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    // 다음 재평가 시간 설정
    SetNextTickTime(NodeMemory, ReevaluateInterval);

    // 이동 중 재평가를 사용하지 않는 경우
    if (!bReevaluateWhileMoving)
    {
        return;
    }

    // 하위 우선순위 중단 설정일 때만 검사
    if (GetFlowAbortMode() != EBTFlowAbortMode::LowerPriority)
    {
        return;
    }

    // 현재 실행 중인 BT 노드 확인
    const UBTNode* ActiveNode = OwnerComp.GetActiveNode();

    // 이동 Task 실행 중에만 재평가
    if (!Cast<UROPBTTask_MoveToWithMontage>(ActiveNode))
    {
        return;
    }

    // 조건 재검사 및 상위 우선순위 분기 전환 요청
    ConditionalFlowAbort(
        OwnerComp,
        EBTDecoratorAbortRequest::ConditionResultChanged
    );
}
