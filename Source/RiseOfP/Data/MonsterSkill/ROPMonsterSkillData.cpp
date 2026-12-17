// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPMonsterSkillData.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

#if WITH_EDITOR
#include <Misc/DataValidation.h>
#endif

bool UROPMonsterSkillData::IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation) const
{
    /* 거리·각도 판정은 콤보 연결 조건과 같은 함수를 쓴다 (각도 표기가 같다) */
    return UROPGameplayFunctionLibrary::IsTargetInRange(SelfLocation, SelfRotation, TargetLocation, DistanceMin, DistanceMax, AngleStart, AngleEnd);
}

#if WITH_EDITOR
EDataValidationResult UROPMonsterSkillData::IsDataValid(FDataValidationContext& Context) const
{
    EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

    if (ActionName.IsNone())
    {
        Context.AddError(FText::FromString(TEXT("ActionName is empty")));
        Result = EDataValidationResult::Invalid;
    }

    if (CooldownMax < CooldownMin || InitialCooldownMax < InitialCooldownMin || GroupCooldownMax < GroupCooldownMin || GlobalCooldownMax < GlobalCooldownMin)
    {
        Context.AddError(FText::FromString(TEXT("Cooldown Max is smaller than Min")));
        Result = EDataValidationResult::Invalid;
    }

    return Result;
}
#endif
