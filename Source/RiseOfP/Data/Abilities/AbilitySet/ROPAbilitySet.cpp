// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAbilitySet.h"

bool UROPAbilitySet::IsValid() const
{
    for (const FROPAbilityGrantInfo& AbilityGrantInfo : GrantAbilities)
    {
        if (!AbilityGrantInfo.IsValid())
        {
            return false;
        }
    }

    for (const FROPApplyGameplayEffectInfo& ApplyGameplayEffect : GameplayEffects)
    {
        if (!ApplyGameplayEffect.IsValid())
        {
            return false;
        }
    }

    return true;
}