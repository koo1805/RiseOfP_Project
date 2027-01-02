// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <AttributeSet.h>
#include "ROPCharacterInfoUILayoutData.generated.h"

/* 능력치 한 줄의 값을 쓰는 방식 */
UENUM(BlueprintType)
enum class EROPCharacterStatFormat : uint8
{
    // 값 하나 (예 : 공격력 120)
    Number        UMETA(DisplayName = "Number"),
    // 현재 / 최대 (예 : HP 711 / 711)
    CurrentAndMax UMETA(DisplayName = "Current / Max"),
    // 값과 MaxAttribute에 대한 비율 (예 : 가드리게인 160 (22.5%))
    PercentOfMax  UMETA(DisplayName = "Value (% of Max)"),
    // 페이블 칸 그림 (값 = 점수)
    FableSlots    UMETA(DisplayName = "Fable Slots"),
};

/* 능력치 한 줄 */
USTRUCT(BlueprintType)
struct FROPCharacterStatLayout
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CharacterInfo")
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CharacterInfo")
    EROPCharacterStatFormat Format = EROPCharacterStatFormat::Number;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CharacterInfo")
    FGameplayAttribute Attribute;

    /* 최대값 (Current / Max, Value (% of Max)에서만 쓴다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "CharacterInfo")
    FGameplayAttribute MaxAttribute;
};

/**
 * 캐릭터 정보 창에 보일 능력치 줄. AttributeSet에 능력치가 늘면 여기에 줄만 더하면 된다.
 * 기본 능력(생명력, 지구력 등)의 이름은 강화 창과 같은 UROPGrowthUILayoutData를 쓴다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPCharacterInfoUILayoutData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 일반 능력 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CharacterInfo", meta = (TitleProperty = "Label"))
    TArray<FROPCharacterStatLayout> NormalStats;

    /* 공격 능력 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CharacterInfo", meta = (TitleProperty = "Label"))
    TArray<FROPCharacterStatLayout> AttackStats;

    /* 방어력 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "CharacterInfo", meta = (TitleProperty = "Label"))
    TArray<FROPCharacterStatLayout> DefenseStats;
};
