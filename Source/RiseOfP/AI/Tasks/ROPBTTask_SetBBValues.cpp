// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_SetBBValues.h"
#include <BehaviorTree/BlackboardComponent.h>

UROPBTTask_SetBBValues::UROPBTTask_SetBBValues(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("블랙보드 키들 값 세팅");
}

EBTNodeResult::Type UROPBTTask_SetBBValues::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    if (!BBComp)
    {
        return EBTNodeResult::Failed;
    }

    for (const FROPBlackboardValue& Value : BBValues)
    {
        if (Value.BlackboardKey.GetSelectedKeyID() ==
            FBlackboard::InvalidKey)
        {
            continue;
        }

        FName KeyName = Value.BlackboardKey.SelectedKeyName;

        switch (Value.Type)
        {
        case EROPBBType::Bool:
            BBComp->SetValueAsBool(KeyName, Value.BoolValue);
            break;
        case EROPBBType::Int:
            BBComp->SetValueAsInt(KeyName, Value.IntValue);
            break;
        case EROPBBType::Float:
            BBComp->SetValueAsFloat(KeyName, Value.FloatValue);
            break;
        default:
            continue;
        }
    }
    return EBTNodeResult::Succeeded;
}

void UROPBTTask_SetBBValues::InitializeFromAsset(UBehaviorTree& Asset)
{
    Super::InitializeFromAsset(Asset);

    if (const UBlackboardData* BBAsset = GetBlackboardAsset())
    {
        for (FROPBlackboardValue& Value : BBValues)
        {
            Value.BlackboardKey.ResolveSelectedKey(*BBAsset);
        }
    }
}