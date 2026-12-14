// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Services/ROPBTService_UpdateTarget.h"
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/ROPCharacterBase.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>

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

            /* 대상이 없다가 처음 생기면 등장 대기 중인 몬스터를 깨운다 (대기 중이 아니면 아무 일도 없음) */
            if (!CurrentTarget)
            {
                SendWakeEvent(*OwnerPawn, NewTarget);
            }
        }
    }
    else if (bClearWhenNoTarget && CurrentTarget)
    {
        /* 이전 타겟을 초기화한다. */
        BlackboardComp->ClearValue(BlackboardKey.SelectedKeyName);
    }


    AActor* Target = Cast<AActor>(BlackboardComp->GetValueAsObject(BlackboardKey.SelectedKeyName));

    // 타깃과의 거리 계산. 
    if(!IsValid(Target))
    {
        BlackboardComp->SetValueAsFloat(
            BBKey::TargetDistanceKey, TNumericLimits<float>::Max());

        BlackboardComp->SetValueAsFloat(
            BBKey::TargetAngleKey, TNumericLimits<float>::Max());

        return;
    }
    
    const float Distance = 
        static_cast<float>(FVector::Dist2D(
            OwnerPawn->GetActorLocation(),
            Target->GetActorLocation()));

    BlackboardComp->SetValueAsFloat(BBKey::TargetDistanceKey, Distance);

    // 타깃과의 각도 계산. 
    // 타깃이 몬스터를 향하는 방향으로 계산해야 마주보고 있을 때 0도로 계산됨.
    FVector ToTarget = Target->GetActorLocation() - OwnerPawn->GetActorLocation();
    ToTarget.Z = 0.0f;

    // 몬스터 정면 기준 -180 ~ 180
    // 양수: 오른쪽, 음수: 왼쪽
    const float DeltaYaw = static_cast<float>(
            FMath::FindDeltaAngleDegrees(
                OwnerPawn->GetActorRotation().Yaw, 
                ToTarget.Rotation().Yaw));

    // 0~360도로 변환. 음수라면 360를 더해서 180+ 로 만든다. 
    const float Angle = DeltaYaw < 0.0f ? DeltaYaw + 360.0f : DeltaYaw;

    BlackboardComp->SetValueAsFloat(BBKey::TargetDistanceKey, Distance);
    BlackboardComp->SetValueAsFloat(BBKey::TargetAngleKey, Angle);
}

void UROPBTService_UpdateTarget::SendWakeEvent(const APawn& OwnerPawn, AActor* NewTarget)
{
    UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&OwnerPawn);
    if (!ASC)
    {
        return;
    }

    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_AI_Opening_Wake;
    EventData.Instigator = NewTarget;
    EventData.Target = NewTarget;
    ASC->HandleGameplayEvent(EventData.EventTag, &EventData);
}
