// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_GetRoamLocation.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BehaviorTreeTypes.h>
#include <Engine/OverlapResult.h>
#include <CollisionQueryParams.h>
#include <NavigationSystem.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Character/Monster/ROPMonsterBase.h>

UROPBTTask_GetRoamLocation::UROPBTTask_GetRoamLocation(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("로밍 위치 얻어오기");
}

EBTNodeResult::Type UROPBTTask_GetRoamLocation::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    AAIController* AIController = OwnerComp.GetAIOwner();
    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    UNavigationSystemV1* NavSystem =
        UNavigationSystemV1::GetCurrent(OwnerComp.GetWorld());

    if (!AIController || !BBComp || !NavSystem)
    {
        return EBTNodeResult::Failed;
    }

    AROPMonsterBase* Monster =
        Cast<AROPMonsterBase>(AIController->GetPawn());

    if (!Monster || !BBComp->IsVectorValueSet(BBKey::HomeLocationKey))
    {
        return EBTNodeResult::Failed;
    }

    const float RoamRadius = Monster->GetRoamRadius();

    if (RoamRadius <= 0.f)
    {
        return EBTNodeResult::Failed;
    }

    const FVector HomeLocation =
        BBComp->GetValueAsVector(BBKey::HomeLocationKey);

    const FVector CurrentLocation = Monster->GetActorLocation();

    FNavLocation ResultLocation;

    for (int32 i = 0; i < MaxAttempts; ++i)
    {
        // 스폰 위치 기준 랜덤 목적지 탐색
        if (!NavSystem->GetRandomReachablePointInRadius(
            HomeLocation, RoamRadius, ResultLocation))
        {
            continue;
        }

        // 현재 위치와 너무 가까우면 재탐색
        if (FVector::DistSquared2D(CurrentLocation, ResultLocation.Location)
            < FMath::Square(MinRoamDistance))
        {
            continue;
        }

        BBComp->SetValueAsVector(
            BBKey::RoamLocationKey, ResultLocation.Location);

        return EBTNodeResult::Succeeded;
    }

    return EBTNodeResult::Failed;
}
