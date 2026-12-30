// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGrowthData.h"
#include <GameplayEffect.h>

int32 UROPGrowthData::GetInitialStat(const FGameplayTag& StatTag) const
{
    return FindStatValue(InitialStats, StatTag);
}

int64 UROPGrowthData::GetUpgradeCost(int32 FromLevel, int32 LevelCount) const
{
    if (FromLevel < InitialLevel || LevelCount < 0)
    {
        return INDEX_NONE;
    }

    int64 TotalCost = 0;
    for (int32 Offset = 0; Offset < LevelCount; ++Offset)
    {
        float LevelCost = 0.f;
        if (!LevelCostCurve.Eval(static_cast<float>(FromLevel + Offset), &LevelCost, TEXT("UROPGrowthData::GetUpgradeCost"))
            || LevelCost <= 0.f)
        {
            /* 커브가 빠졌을 때 공짜로 강화되지 않게 막는다 */
            return INDEX_NONE;
        }

        TotalCost += FMath::RoundToInt64(LevelCost);
    }
    return TotalCost;
}

float UROPGrowthData::CalculateBonus(const FROPGrowthAttributeLink& Link, int32 InitialValue, int32 Value) const
{
    static const FString ContextString(TEXT("UROPGrowthData::CalculateBonus"));

    float InitialConversion = 0.f;
    float Conversion = 0.f;
    if (!Link.ConversionCurve.Eval(static_cast<float>(InitialValue), &InitialConversion, ContextString)
        || !Link.ConversionCurve.Eval(static_cast<float>(Value), &Conversion, ContextString))
    {
        return 0.f;
    }
    return (Conversion - InitialConversion) * Link.Scale;
}

void UROPGrowthData::BuildBonusMagnitudes(const TArray<FROPGrowthStatEntry>& Stats, TMap<FGameplayTag, float>& OutMagnitudes) const
{
    OutMagnitudes.Reset();

    for (const FROPGrowthAttributeLink& Link : AttributeLinks)
    {
        if (!Link.DataTag.IsValid())
        {
            continue;
        }

        /* 보너스가 0이어도 항목은 만든다 (GE의 SetByCaller 값이 비면 경고가 난다) */
        float& Magnitude = OutMagnitudes.FindOrAdd(Link.DataTag, 0.f);
        Magnitude += CalculateBonus(Link, GetInitialStat(Link.StatTag), FindStatValue(Stats, Link.StatTag));
    }
}

int32 UROPGrowthData::FindStatValue(const TArray<FROPGrowthStatEntry>& Stats, const FGameplayTag& StatTag)
{
    const FROPGrowthStatEntry* Entry = Stats.FindByPredicate([&StatTag](const FROPGrowthStatEntry& Each)
    {
        return Each.StatTag == StatTag;
    });
    return Entry ? Entry->Value : 0;
}