// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_IsBlocked.h"
#include <Engine/World.h>
#include <Engine/HitResult.h>
#include <CollisionQueryParams.h>
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BehaviorTreeTypes.h>

#include <AI/Defines/ROPAIConsts.h>

UROPBTDecorator_IsBlocked::UROPBTDecorator_IsBlocked(const FObjectInitializer& ObjectInitializer)
{
    bNotifyTick = true;
    bTickIntervals = true;
    FlowAbortMode = EBTFlowAbortMode::LowerPriority;
    NodeName = TEXT("경로에 장애물이 있는지 검사");
}

bool UROPBTDecorator_IsBlocked::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return false;
    }

    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    AActor* TargetActor = Cast<AActor>(BBComp ? BBComp->GetValueAsObject(BBKey::TargetActorKey) : nullptr);
    if (!TargetActor)
    {
        return false;
    }

    UWorld* World = Monster->GetWorld();
    if (!IsValid(World) || !World)
    {
        return false;
    }

    // 캐릭터 위치 사이 검사. 필요하면 공격 높이에 맞게 조정.
    const FVector Start = Monster->GetActorLocation();
    const FVector End = TargetActor->GetActorLocation();

    FCollisionQueryParams Params(
        SCENE_QUERY_STAT(AttackObstacleCheck), false);

    // 자기 자신과 공격 대상은 차단물 검사에서 제외
    Params.AddIgnoredActor(Monster);
    Params.AddIgnoredActor(TargetActor);

    FHitResult Hit;
    const bool bBlocked = World->LineTraceSingleByChannel(
        Hit,
        Start,
        End,
        ECC_Visibility,
        Params);

    // 벽 등 다른 물체에 막혔다면 공격 불가
    return !bBlocked;
}

void UROPBTDecorator_IsBlocked::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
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
