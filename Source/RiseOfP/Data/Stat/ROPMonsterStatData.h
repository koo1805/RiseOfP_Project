// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include <GameplayTagContainer.h>
#include "ROPMonsterStatData.generated.h"

class UGameplayEffect;

/* 몬스터 스텟 데이터 테이블 행 구조체 */
USTRUCT(BlueprintType)
struct FROPMonsterStatData : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, meta = (Categories = "Data.Stat"))
    TMap<FGameplayTag, float> StatValues;
    
    /* 처치 시 플레이어 한 명이 받는 에르고 (원작 NPCInfo의 _exp) */
    UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0"))
    int32 ErgoReward = 0;

    /* 같은 대상을 노리는 다른 몬스터가 대상 주변에 이만큼 있으면 잠시 물러난다. 0이면 물러나지 않는다 (원작 NPCInfo의 _check_target_near_ally_num) */
    UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0"))
    int32 PassiveAllyCount = 0;

    /* 퍼펫 스트링에 맞으면 플레이어 앞으로 끌려오는지. 끄면 피해만 받는다 (원작 NPCInfo의 _grapplegun_hit_type이 E_BOTH면 켠다) */
    UPROPERTY(EditDefaultsOnly)
    bool bCanBeWirePulled = false;
};

/* 몬스터 스탯 데이터 초기화 구조체 */
USTRUCT(BlueprintType)
struct FROPMonsterStatInitializeData
{
    GENERATED_BODY()

    /* Stat 초기화에 사용되는 Gameplay Effect(Set-by-Caller) */
    UPROPERTY(EditDefaultsOnly, Category = "Effects")
    TSubclassOf<UGameplayEffect> InitStatGameplayEffect;

    /* 참조되는 Stat 정보 DataTable Handle */
    UPROPERTY(EditDefaultsOnly, Category = "Attributes")
    FDataTableRowHandle StatDataTableHandle;

public:
    bool IsValid() const;
};