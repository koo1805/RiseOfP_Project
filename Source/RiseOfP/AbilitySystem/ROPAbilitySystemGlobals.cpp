// Fill out your copyright notice in the Description page of Project Settings.

#include "AbilitySystem/ROPAbilitySystemGlobals.h"
#include <AbilitySystem/ROPGameplayEffectContext.h>

FGameplayEffectContext* UROPAbilitySystemGlobals::AllocGameplayEffectContext() const
{
    return new FROPGameplayEffectContext();
}
