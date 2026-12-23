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

void FROPComboStart::PostSerialize(const FArchive& Ar)
{
    if (Ar.IsLoading() && RequiredTag_DEPRECATED.IsValid())
    {
        RequiredTags.AddTag(RequiredTag_DEPRECATED);
        RequiredTag_DEPRECATED = FGameplayTag();
    }
}

FName FROPComboData::FindStartAction(const FGameplayTag& InputTag, const FGameplayTagContainer& OwnerTags) const
{
    for (const FROPComboStart& Start : Starts)
    {
        if (Start.InputTag != InputTag)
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
