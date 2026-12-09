// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Services/ROPBTService_UpdateTarget.h"
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/ROPCharacterBase.h>

UROPBTService_UpdateTarget::UROPBTService_UpdateTarget(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Update Target");

    /* 노드가 활성화되는 순간에도 한 번 갱신 (첫 Tick까지 기다리지 않게) */
    bNotifyBecomeRelevant = true;
    bNotifyTick = true;

    Interval = 0.5f;
    RandomDeviation = 0.1f;

    /* 액터 키만 고를 수 있게, 기본 키 이름은 TargetActor */
    BlackboardKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UROPBTService_UpdateTarget, BlackboardKey), AActor::StaticClass());
    BlackboardKey.SelectedKeyName = TEXT("TargetActor");

    bClearWhenNoTarget = false;
}

void UROPBTService_UpdateTarget::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    Super::OnBecomeRelevant(OwnerComp, NodeMemory);
    UpdateTarget(OwnerComp);
}

void UROPBTService_UpdateTarget::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
    UpdateTarget(OwnerComp);
}

void UROPBTService_UpdateTarget::UpdateTarget(UBehaviorTreeComponent& OwnerComp) const
{
    const AROPAIController* AIController = Cast<AROPAIController>(OwnerComp.GetAIOwner());
    const APawn* OwnerPawn = AIController ? AIController->GetPawn() : nullptr;
    UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();
    if (!OwnerPawn || !BlackboardComp)
    {
        return;
    }

    const TArray<TObjectPtr<AROPCharacterBase>>& Candidates = AIController->GetCandidateCharacters();
    AActor* CurrentTarget = Cast<AActor>(BlackboardComp->GetValueAsObject(BlackboardKey.SelectedKeyName));
    AActor* NewTarget = Candidates.IsEmpty() ? nullptr : SelectTarget(*AIController, *OwnerPawn, Candidates, CurrentTarget);

    if (NewTarget)
    {
        /* 새로 발견한 타겟과 이전 타겟이 다른경우 새로 갱신한다. */
        if (NewTarget != CurrentTarget)
        {
            BlackboardComp->SetValueAsObject(BlackboardKey.SelectedKeyName, NewTarget);
        }
    }
    else if (bClearWhenNoTarget && CurrentTarget)
    {
        /* 이전 타겟을 초기화한다. */
        BlackboardComp->ClearValue(BlackboardKey.SelectedKeyName);
    }


    AActor* Target = Cast<AActor>(BlackboardComp->GetValueAsObject(BlackboardKey.SelectedKeyName));

    const float Distance = IsValid(Target) ?
        static_cast<float>(FVector::Dist2D(
            OwnerPawn->GetActorLocation(),
            Target->GetActorLocation()
        )) : TNumericLimits<float>::Max();

    BlackboardComp->SetValueAsFloat(TEXT("TargetDistance"), Distance);
}
