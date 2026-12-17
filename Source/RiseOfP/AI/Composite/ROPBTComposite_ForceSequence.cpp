// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Composite/ROPBTComposite_ForceSequence.h"

UROPBTComposite_ForceSequence::UROPBTComposite_ForceSequence(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("강제 성공 시퀀스");
    bUseNodeDeactivationNotify = true;
}

int32 UROPBTComposite_ForceSequence::GetNextChildHandler(FBehaviorTreeSearchData& SearchData, int32 PrevChild, EBTNodeResult::Type LastResult) const
{
    int32 NextChild = BTSpecialChild::ReturnToParent;

    /* 첫 진입: 0번 자식 ㄱㄱ */
    if (PrevChild == BTSpecialChild::NotInitialized)
    {
        NextChild = 0;
    }
    /* 다음 자식이 유효하다면 다음 자식으로 이동 */
    else if((PrevChild + 1) < GetChildrenNum())
    {
        NextChild = PrevChild + 1;
    }

    return NextChild;
}

void UROPBTComposite_ForceSequence::NotifyNodeDeactivation(FBehaviorTreeSearchData& SearchData, EBTNodeResult::Type& NodeResult) const
{
    /* 중단된 경우가 아니라면 무조건 성공으로 덮어쓰기 */
    if (NodeResult != EBTNodeResult::Aborted)
    {
        NodeResult = EBTNodeResult::Succeeded;
    }
}
