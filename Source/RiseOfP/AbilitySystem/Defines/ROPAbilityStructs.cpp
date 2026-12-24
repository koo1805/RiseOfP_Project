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

        /* 직전 동작 조건이 있는 줄은 FindStartActionWithPrevious가 본다 */
        if (!Start.RequiredPreviousActions.IsEmpty())
        {
            continue;
        }

        if (!OwnerTags.HasAll(Start.RequiredTags))
        {
            continue;
        }

        return Start.StartAction;
    }

    return NAME_None;
}

FName FROPComboData::FindStartActionWithPrevious(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnerTags, const FName& PreviousAction) const
{
    if (!PreviousAction.IsNone())
    {
        for (const FROPComboStart& Start : Starts)
        {
            if (Start.InputTag != InputTag || !Start.RequiredPreviousActions.Contains(PreviousAction))
            {
                continue;
            }

            if (!OwnerTags.HasAll(Start.RequiredTags))
            {
                continue;
            }

            return Start.StartAction;
        }
    }

    return FindStartAction(InputTag, OwnerTags);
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
        /* 꺼 둔 연결은 없는 것으로 친다 */
        if (Link.bEnabled && Link.InputTag == InputTag && Link.ApplyWindowTag == ApplyWindowTag)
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

const FROPComboFallAttack* FROPComboData::FindFallAttack(const FGameplayTagContainer& OwnerTags) const
{
    for (const FROPComboFallAttack& FallAttack : FallAttacks)
    {
        if (FallAttack.IsSet() && OwnerTags.HasAll(FallAttack.RequiredTags))
        {
            return &FallAttack;
        }
    }

    return nullptr;
}
