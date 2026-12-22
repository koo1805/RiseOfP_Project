#include "AI/Decorators/ROPBTDecorator_CheckGameplayTag.h"

UROPBTDecorator_CheckGameplayTag::UROPBTDecorator_CheckGameplayTag(
    const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("게임플레이 태그 검사");

    /* Observer Aborts 활성화 */
    bAllowAbortNone = true;
    bAllowAbortLowerPri = true;
    bAllowAbortChildNodes = true;

    /* Tick 활성화 */
    bNotifyTick = true;
    bTickIntervals = true;
}

void UROPBTDecorator_CheckGameplayTag::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    SetNextTickTime(NodeMemory, CheckInterval);

    ConditionalFlowAbort(
        OwnerComp,
        EBTDecoratorAbortRequest::ConditionResultChanged
    );
}