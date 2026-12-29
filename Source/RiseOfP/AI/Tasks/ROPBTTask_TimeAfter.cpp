// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_TimeAfter.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTTask_TimeAfter::UROPBTTask_TimeAfter(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("타이머 세팅.");
}

EBTNodeResult::Type UROPBTTask_TimeAfter::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    // 몬스터 스킬 컴포넌트에서 해당 이름의 타이머를 시작한다. 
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

    for (const FROPTimerSetting& Timer : Timers)
    {
        if (Timer.TimerName.IsNone())
        {
            continue;
        }

        // 타이머 초기화
        if (TimerFunctionType == EROPTimerFunctionType::Clear)
        {
            MonsterSkillComponent->ClearTimer(Timer.TimerName);
            continue;
        }

        // 이미 설정된 타이머가 있다면 유지
        if (TimerFunctionType == EROPTimerFunctionType::StartIfAbsent &&
            MonsterSkillComponent->HasTimer(Timer.TimerName))
        {
            continue;
        }

        // 타이머 시간 유효성 검사 
        if (Timer.MinTime < 0.f ||
            Timer.MaxTime <= 0.f ||
            Timer.MinTime > Timer.MaxTime)
        {
            continue;
        }

        // 타이머 시작. 
        MonsterSkillComponent->StartTimer(Timer.TimerName, Timer.MinTime, Timer.MaxTime);
    }

    return EBTNodeResult::Succeeded;
}
