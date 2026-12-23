// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <GameplayAbilitySpecHandle.h>
#include <ActiveGameplayEffectHandle.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <Item/Defines/ROPItemEnums.h>
#include "ROPItemStructs.generated.h"

/* GameplayAbility 목록 */
USTRUCT(BlueprintType)
struct FROPItemGameplayAbilityContainer
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    TArray<FROPAbilityGrantInfo> Abilities;
};

/* GameplayEffect 목록 */
USTRUCT(BlueprintType)
struct FROPItemGameplayEffectContainer
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    TArray<FROPApplyGameplayEffectInfo> ApplyEffects;
};

/* 부여된 Ability Handle */
USTRUCT()
struct FROPGrantedAbilityHandles
{
    GENERATED_BODY()

public:
    TArray<FGameplayAbilitySpecHandle> Handles;
};

/* 적용된 GameplayEffect Handle */
USTRUCT()
struct FROPApplyGameplayEffectsHandles
{
    GENERATED_BODY()

public:
    TArray<FActiveGameplayEffectHandle> Handles;
};

/* 아이템 기본 정보 */
USTRUCT(BlueprintType)
struct FROPItemBasicInfo
{
    GENERATED_BODY()

    /* 아이템 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    FText ItemName;

    /* 아이템 설명 (정보 창 첫 번째 설명 : 효과, 원작 Tooltip1) */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (MultiLine = true))
    FText Description;

    /* 두 번째 설명 (배경 이야기 등, 원작 Tooltip2). 비우면 정보 창에서 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (MultiLine = true))
    FText LoreText;

    /* 아이템 아이콘 */
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    TSoftObjectPtr<class UTexture2D> Icon;

    /* 아이템 종류 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (Categories = "Item.Categories"))
    FGameplayTag ItemCategory;
    
    /* 보유 방식(스택형/고유형/개별형) -> (Stackable, Unique, Instance) */
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    EROPItemStackType StackType = EROPItemStackType::Instance;

    /* 아이템 최대 중첩 수량 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (ClampMin = "1", UIMin = "1", 
        EditCondition = "StackType==EROPItemStackType::Stackable", EditConditionHides))
    int32 MaxStackCount = 1;
    
    /* 인벤토리 섹션 내에서 정렬 순서를 위한 값 */
    UPROPERTY(EditDefaultsOnly, Category="Item", meta = (ClampMin = "0", UIMin = "0"))
    int32 SortOrder = 0;
};

/* 초기 보유 아이템 정보 */
USTRUCT(BlueprintType)
struct FROPInitialItemEntry
{
    GENERATED_BODY()

public:
    /* 아이템 ID */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (AllowedTypes = "ROPItem"))
    FPrimaryAssetId ItemId;

    /* 수량 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (ClampMin = "1", UIMin = "1"))
    int32 Quantity = 1;

    /* 처음부터 장착할 슬롯. 비워 두면 보유만 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag EquipSlotTag;
};

/* 드랍 아이템 (종류 + 수량) */
USTRUCT(BlueprintType)
struct FROPDropItem
{
    GENERATED_BODY()

public:
    /* 아이템 ID */
    UPROPERTY(EditDefaultsOnly, Category = "Drop", meta = (AllowedTypes = "ROPItem"))
    FPrimaryAssetId ItemId;

    /* 수량 */
    UPROPERTY(EditDefaultsOnly, Category = "Drop", meta = (ClampMin = "1", UIMin = "1"))
    int32 Quantity = 1;
};

/* 드랍 묶음 안의 후보 아이템 */
USTRUCT(BlueprintType)
struct FROPWeightedDropItem
{
    GENERATED_BODY()

public:
    UPROPERTY(EditDefaultsOnly, Category = "Drop")
    FROPDropItem Item;

    /* 묶음 안에서 뽑힐 비중. 0이면 뽑히지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Drop", meta = (ClampMin = "0", UIMin = "0"))
    float Weight = 1.f;
};

/* 드랍 묶음. 뽑히면 Items 중 하나가 비중에 따라 나온다 */
USTRUCT(BlueprintType)
struct FROPDropGroup
{
    GENERATED_BODY()

public:
    /* 추첨 1회당 이 묶음이 뽑힐 확률 (0.3 = 30%) */
    UPROPERTY(EditDefaultsOnly, Category = "Drop", meta = (ClampMin = "0", ClampMax = "1", UIMin = "0", UIMax = "1"))
    float DropChance = 0.f;

    UPROPERTY(EditDefaultsOnly, Category = "Drop")
    TArray<FROPWeightedDropItem> Items;
};