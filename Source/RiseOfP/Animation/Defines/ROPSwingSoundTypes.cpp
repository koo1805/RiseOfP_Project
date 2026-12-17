// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSwingSoundTypes.h"
#include <Sound/SoundBase.h>

USoundBase* FROPSwingSoundSet::GetSound(EROPSwingSoundWeight Weight) const
{
    const TObjectPtr<USoundBase> Slots[] = { VeryLight, Light, Medium, Heavy, VeryHeavy };
    constexpr int32 Num = UE_ARRAY_COUNT(Slots);

    const int32 Wanted = FMath::Clamp(static_cast<int32>(Weight), 0, Num - 1);
    if (Slots[Wanted])
    {
        return Slots[Wanted].Get();
    }

    /* 비어 있으면 가까운 칸부터 (같은 거리면 가벼운 쪽) */
    for (int32 Distance = 1; Distance < Num; ++Distance)
    {
        const int32 Lighter = Wanted - Distance;
        if (Lighter >= 0 && Slots[Lighter])
        {
            return Slots[Lighter].Get();
        }

        const int32 Heavier = Wanted + Distance;
        if (Heavier < Num && Slots[Heavier])
        {
            return Slots[Heavier].Get();
        }
    }

    return nullptr;
}
