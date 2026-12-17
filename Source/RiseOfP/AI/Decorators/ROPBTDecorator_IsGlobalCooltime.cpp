// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_IsGlobalCooltime.h"
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AIController.h>
#include "GameFramework/Character.h"


UROPBTDecorator_IsGlobalCooltime::UROPBTDecorator_IsGlobalCooltime()
{
    NodeName = TEXT("글쿨중");
    bNotifyTick = true;
    bTickIntervals = true;
}

bool UROPBTDecorator_IsGlobalCooltime::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    APawn* Character = AIController ? AIController->GetPawn() : nullptr;

    // 스킬 컴포넌트에서 글쿨 체크
    UROPMonsterSkillComponent* SkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Character);
    if (!SkillComponent)
    {
        return false;
    }

    if (SkillComponent->IsSkillGlobalReady())
    {
        return false;
    }

    return true;
}

void UROPBTDecorator_IsGlobalCooltime::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    SetNextTickTime(NodeMemory, 0.1f);

    ConditionalFlowAbort(
        OwnerComp,
        EBTDecoratorAbortRequest::ConditionResultChanged
    );
}
