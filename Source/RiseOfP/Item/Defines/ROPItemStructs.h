// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <GameplayAbilitySpecHandle.h>
#include <ActiveGameplayEffectHandle.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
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

    /* 아이템 설명 */
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    FText Description;

    /* 아이템 아이콘 */
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    TSoftObjectPtr<class UTexture2D> Icon;

    /* 아이템 종류 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (Categories = "Item.Categories"))
    FGameplayTag ItemCategory;

    /* 아이템 최대 중첩 수량 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (ClampMin = "1", UIMin = "1"))
    int32 MaxStackCount = 1;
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
