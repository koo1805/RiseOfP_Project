// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMonsterComboStructs.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

bool FROPMonsterComboLinkExtension::IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation) const
{
    return UROPGameplayFunctionLibrary::IsTargetInRange(SelfLocation, SelfRotation, TargetLocation, DistanceMin, DistanceMax, AngleStart, AngleEnd);
}

bool FROPMonsterComboLinkExtension::RollChance() const
{
    if (Chance >= 100.f)
    {
        return true;
    }

    return FMath::FRandRange(0.f, 100.f) < Chance;
}
