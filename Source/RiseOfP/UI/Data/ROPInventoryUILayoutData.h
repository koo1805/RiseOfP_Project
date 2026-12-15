// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <GameplayTagContainer.h>
#include "Item/Defines/ROPItemEnums.h"
#include "ROPInventoryUILayoutData.generated.h"

class UTexture2D;

/* 탭 안의 섹션 하나 (예 : 소모품 탭의 "기본 아이템") */
USTRUCT(BlueprintType)
struct FROPInventoryUISectionLayout
{
    GENERATED_BODY()

    /* 이 섹션에 넣을 아이템 카테고리. 섹션 배열을 앞에서부터 보고 처음 MatchesTag가 맞는 섹션에 넣는다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (Categories = "Item.Categories"))
    FGameplayTag CategoryTag;

    /* 섹션 소제목 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    FText Title;

    /* 칸 모양 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    EROPInventoryEntryType EntryType = EROPInventoryEntryType::Small;
};

/* 인벤토리 탭 하나 (대분류) */
USTRUCT(BlueprintType)
struct FROPInventoryUITabLayout
{
    GENERATED_BODY()

    /* 이 탭에 속하는 아이템 카테고리 (MatchesTag). 탭 배열을 앞에서부터 보고 처음 맞는 탭에 속한다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (Categories = "Item.Categories"))
    FGameplayTag CategoryTag;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory")
    TSoftObjectPtr<UTexture2D> Icon;

    /* 배열 순서 = 화면에 보이는 섹션 순서 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Inventory", meta = (TitleProperty = "Title"))
    TArray<FROPInventoryUISectionLayout> Sections;
};

/**
 * 인벤토리 창의 탭과 섹션 구성 (에셋 하나에 모든 탭).
 *
 *  - 아이템별 정보가 아니라 대분류(탭)와 섹션의 표시·배치 정보다
 *  - HUD가 UROPViewModelInventory::SetLayout으로 한 번 넘긴다
 *  - 어느 섹션에도 맞지 않는 아이템은 Fallback 섹션(Small 칸)에 들어간다
 *  - 어느 탭에도 맞지 않는 아이템은 인벤토리에 보이지 않는다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPInventoryUILayoutData : public UDataAsset
{
    GENERATED_BODY()

public:
    /* 아이템 카테고리가 속하는 탭 번호. 없으면 INDEX_NONE */
    int32 FindTabIndex(const FGameplayTag& ItemCategory) const;

    /* 탭 안에서 아이템 카테고리가 들어갈 섹션 번호. 없으면 INDEX_NONE (= Fallback 섹션) */
    int32 FindSectionIndex(int32 TabIndex, const FGameplayTag& ItemCategory) const;

#if WITH_EDITOR
    /* 비었거나 겹치는 태그, 앞 항목에 가려 아무것도 들어갈 수 없는 탭·섹션을 표시한다 */
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

public:
    /* 배열 순서 = 탭 순서 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory", meta = (TitleProperty = "Label"))
    TArray<FROPInventoryUITabLayout> Tabs;

    /* 어느 섹션에도 맞지 않는 아이템을 모은 섹션의 소제목 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Inventory")
    FText FallbackSectionTitle;
};