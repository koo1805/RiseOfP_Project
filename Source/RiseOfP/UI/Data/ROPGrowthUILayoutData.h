// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <AttributeSet.h>
#include <GameplayTagContainer.h>
#include "ROPGrowthUILayoutData.generated.h"

class UTexture2D;

/* 강화 창의 스탯 한 줄 */
USTRUCT(BlueprintType)
struct FROPGrowthUIStatLayout
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth", meta = (Categories = "Growth.Stat"))
    FGameplayTag StatTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth")
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth")
    TSoftObjectPtr<UTexture2D> Icon;
};

/* 미리보기에 보일 능력치 한 줄. 여기에 없는 능력치는 보이지 않는다 (아직 효과가 없는 능력치는 넣지 않는다) */
USTRUCT(BlueprintType)
struct FROPGrowthUIPreviewLayout
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth")
    FText Label;

    /* 현재값을 읽을 Attribute (예 : MaxHealth) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth")
    FGameplayAttribute Attribute;

    /* UROPGrowthData의 능력치 연결과 잇는 SetByCaller 태그. 이 태그의 연결이 없으면 줄이 보이지 않는다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Growth")
    FGameplayTag DataTag;
};

/**
 * 강화 창의 표시 정보 (이름, 아이콘, 미리보기 줄). 계산에 쓰는 값은 UROPGrowthData에 있다.
 * HUD가 UROPViewModelGrowth::SetLayout으로 한 번 넘긴다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPGrowthUILayoutData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 배열 순서 = 화면 순서 (위젯 Base_0 ~ Base_5) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (TitleProperty = "Label"))
    TArray<FROPGrowthUIStatLayout> Stats;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Growth", meta = (TitleProperty = "Label"))
    TArray<FROPGrowthUIPreviewLayout> PreviewRows;
};