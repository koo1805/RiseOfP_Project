// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <Engine/CurveTable.h>
#include <GameplayTagContainer.h>
#include "ROPGrowthData.generated.h"

class UGameplayEffect;

/* 강화 스탯 하나와 값 (보유 스탯이면 현재 값, 강화 요청이면 올릴 양) */
USTRUCT(BlueprintType)
struct FROPGrowthStatEntry
{
    GENERATED_BODY()

public:
    /* 스탯 종류 (Growth.Stat 하위 태그) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth", meta = (Categories = "Growth.Stat"))
    FGameplayTag StatTag;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Growth")
    int32 Value = 0;
};

/* 스탯 하나가 능력치 하나를 올리는 규칙. 보너스 = (변환값[현재 스탯] - 변환값[시작 스탯]) x 배율 */
USTRUCT(BlueprintType)
struct FROPGrowthAttributeLink
{
    GENERATED_BODY()

public:
    /* 올리는 스탯 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (Categories = "Growth.Stat"))
    FGameplayTag StatTag;

    /* 강화 GE에 값을 넘길 SetByCaller 태그. 여러 스탯이 같은 태그를 쓰면 더해진다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (Categories = "Data.Growth"))
    FGameplayTag DataTag;

    /* 스탯 값(1~100) → 변환값 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
    FCurveTableRowHandle ConversionCurve;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
    float Scale = 1.f;
};

/**
 * 플레이어 강화 설정 (시작 레벨·스탯, 비용, 스탯 → 능력치 변환)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPGrowthData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 시작 스탯. 없는 스탯이면 0 */
    int32 GetInitialStat(const FGameplayTag& StatTag) const;

    /* FromLevel에서 LevelCount만큼 올리는 총비용. 계산할 수 없으면 INDEX_NONE(-1) */
    int64 GetUpgradeCost(int32 FromLevel, int32 LevelCount) const;

    /* 스탯이 InitialValue에서 Value가 됐을 때 연결 하나가 주는 보너스. 서버 적용과 강화 화면의 예상치가 함께 쓴다 */
    float CalculateBonus(const FROPGrowthAttributeLink& Link, int32 InitialValue, int32 Value) const;

    /* 스탯 목록으로 강화 GE에 넘길 보너스(SetByCaller 태그 → 값)를 계산한다 */
    void BuildBonusMagnitudes(const TArray<FROPGrowthStatEntry>& Stats, TMap<FGameplayTag, float>& OutMagnitudes) const;

    int32 GetMaxStatValue() const { return MaxStatValue; }
    const TArray<FROPGrowthAttributeLink>& GetAttributeLinks() const { return AttributeLinks; }

    /* 목록에서 스탯 값을 찾는다. 없으면 0 */
    static int32 FindStatValue(const TArray<FROPGrowthStatEntry>& Stats, const FGameplayTag& StatTag);

public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1"))
    int32 InitialLevel = 10;

    /* 시작 스탯. 여기 있는 스탯만 강화할 수 있다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (TitleProperty = "StatTag"))
    TArray<FROPGrowthStatEntry> InitialStats;

    /* 스탯 하나의 상한 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (ClampMin = "1"))
    int32 MaxStatValue = 100;

    /* 현재 레벨 → 다음 레벨로 올리는 비용 (에르고) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
    FCurveTableRowHandle LevelCostCurve;

    /* 스탯 → 능력치 연결 목록 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (TitleProperty = "DataTag"))
    TArray<FROPGrowthAttributeLink> AttributeLinks;

    /* 보너스를 적용할 GE (Infinite, Add (Base), SetByCaller) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
    TSubclassOf<UGameplayEffect> GrowthEffectClass;

    /* 무기 보정 커브 테이블 (3단계에서 사용) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth")
    TObjectPtr<UCurveTable> WeaponCorrectionTable;
};