// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBTService_UpdateTarget_Nearest.h"
#include <Character/ROPCharacterBase.h>

UROPBTService_UpdateTarget_Nearest::UROPBTService_UpdateTarget_Nearest(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Update Target - Nearest");
    SwitchDistanceMargin = 200.f;
}

AActor* UROPBTService_UpdateTarget_Nearest::SelectTarget(const AROPAIController& AIController, const APawn& OwnerPawn,
    const TArray<TObjectPtr<AROPCharacterBase>>& Candidates, AActor* CurrentTarget) const
{
    const FVector OwnerLocation = OwnerPawn.GetActorLocation();

    AROPCharacterBase* Nearest = nullptr;
    double NearestDist = TNumericLimits<double>::Max();
    bool bCurrentTargetIsCandidate = false;

    for (AROPCharacterBase* Candidate : Candidates)
    {
        if (!IsValid(Candidate))
        {
            continue;
        }

        bCurrentTargetIsCandidate |= (Candidate == CurrentTarget);

        const double Dist = FVector::Dist(OwnerLocation, Candidate->GetActorLocation());
        if (Dist < NearestDist)
        {
            Nearest = Candidate;
            NearestDist = Dist;
        }
    }

    /* 지금 대상이 아직 후보에 있으면, 충분히 더 가까운 캐릭터가 있을 때만 바꾼다 */
    if (bCurrentTargetIsCandidate && Nearest && Nearest != CurrentTarget)
    {
        const double CurrentDist = FVector::Dist(OwnerLocation, CurrentTarget->GetActorLocation());
        if (CurrentDist - NearestDist < SwitchDistanceMargin)
        {
            return CurrentTarget;
        }
    }

    return Nearest;
}
