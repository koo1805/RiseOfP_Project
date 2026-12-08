// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerStat.h"
#include <GameplayEffect.h>

bool UROPPlayerStat::IsValid() const
{
    return nullptr != InitStatGameplayEffect;
}