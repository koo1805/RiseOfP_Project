// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_ModifyBBInt.h"

#include "BehaviorTree/BlackboardComponent.h"
#include "BehaviorTree/Blackboard/BlackboardKeyType_Int.h"

UROPBTTask_ModifyBBInt::UROPBTTask_ModifyBBInt(
    const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("블랙보드 정수 증감");

    /* Int 타입만 선택 가능 */
    BlackboardKey.AddIntFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTTask_ModifyBBInt, BlackboardKey));
}

EBTNodeResult::Type UROPBTTask_ModifyBBInt::ExecuteTask(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory)
{
    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();

    if (!BBComp)
    {
        return EBTNodeResult::Failed;
    }

    /* 이름이 아닌 키로 변수를 찾는다 */
    const FBlackboard::FKey KeyID = BlackboardKey.GetSelectedKeyID();

    if (KeyID == FBlackboard::InvalidKey ||
        BBComp->GetKeyType(KeyID) != UBlackboardKeyType_Int::StaticClass())
    {
        return EBTNodeResult::Failed;
    }

    const int32 CurrentValue = BBComp->GetValue<UBlackboardKeyType_Int>(KeyID);

    /* 값 계산 */
    const int64 NewValue = static_cast<int64>(CurrentValue) + Delta;

    if (NewValue < MIN_int32 || NewValue > MAX_int32)
    {
        return EBTNodeResult::Failed;
    }

    BBComp->SetValue<UBlackboardKeyType_Int>(KeyID, static_cast<int32>(NewValue));

    return EBTNodeResult::Succeeded;
}

FString UROPBTTask_ModifyBBInt::GetStaticDescription() const
{
    return FString::Printf(
        TEXT("%s\n%s : %+d"),
        *Super::GetStaticDescription(),
        *BlackboardKey.SelectedKeyName.ToString(),
        Delta);
}
