#include "ROPAbilityStructs.h"
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <GameplayEffect.h>

bool FROPAbilityGrantInfo::IsValid() const
{
    return AbilityClass != nullptr;
}

bool FROPApplyGameplayEffectInfo::IsValid() const
{
    return ApplyGameplayEffectClass != nullptr;
}

FName FROPComboData::FindStartAction(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnerTags) const
{
    for (const FROPComboStart& Start : Starts)
    {
        if (Start.InputTag != InputTag)
        {
            continue;
        }

        if (Start.RequiredTag.IsValid() && !OwnerTags.HasTag(Start.RequiredTag))
        {
            continue;
        }

        return Start.StartAction;
    }

    return NAME_None;
}

const FROPComboLink* FROPComboData::FindLink(const FName& CurrentAction, const FGameplayTag& InputTag, const FGameplayTag& ApplyWindowTag) const
{
    const TArray<FROPComboLink>* Links = FindLinks(CurrentAction);
    if (!Links)
    {
        return nullptr;
    }

    for (const FROPComboLink& Link : *Links)
    {
        if (Link.InputTag == InputTag && Link.ApplyWindowTag == ApplyWindowTag)
        {
            return &Link;
        }
    }

    return nullptr;
}

const TArray<FROPComboLink>* FROPComboData::FindLinks(const FName& CurrentAction) const
{
    const FROPComboStep* Step = Steps.Find(CurrentAction);

    return Step ? &Step->Links : nullptr;
}

bool FROPComboLinkCondition::IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation) const
{
    if (!bEnabled)
    {
        return true;
    }

    const FVector ToTarget2D = FVector(TargetLocation.X - SelfLocation.X, TargetLocation.Y - SelfLocation.Y, 0.f);
    const float Distance = ToTarget2D.Size();
    if (Distance < DistanceMin)
    {
        return false;
    }

    if (DistanceMax > 0.f && Distance > DistanceMax)
    {
        return false;
    }

    /* Yaw 차이 (-180~180, 양수 = 오른쪽 = 시계 방향) -> 0~360 */
    const float DeltaYaw = FMath::FindDeltaAngleDegrees(SelfRotation.Yaw, ToTarget2D.Rotation().Yaw);
    const float ClockwiseAngle = DeltaYaw < 0.f ? DeltaYaw + 360.f : DeltaYaw;

    return IsAngleInRange(ClockwiseAngle);
}

bool FROPComboLinkCondition::RollChance() const
{
    if (!bEnabled || Chance >= 100.f)
    {
        return true;
    }

    return FMath::FRandRange(0.f, 100.f) < Chance;
}

bool FROPComboLinkCondition::IsAngleInRange(float ClockwiseAngle) const
{
    const float Start = FMath::Fmod(AngleStart, 360.f);
    const float End = FMath::Fmod(AngleEnd, 360.f);
    if (FMath::IsNearlyEqual(Start, End))
    {
        return true;
    }

    /* Start에서 시계 방향으로 End까지 (0도를 넘어가는 범위 포함) */
    return Start < End
        ? (ClockwiseAngle >= Start && ClockwiseAngle <= End)
        : (ClockwiseAngle >= Start || ClockwiseAngle <= End);
}
