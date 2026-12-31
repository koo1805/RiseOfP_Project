// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include <GameplayTagContainer.h>
#include "ROPMonsterStatData.generated.h"

class UGameplayEffect;

/* 몬스터 리게인 : 맞아서 잃은 체력의 일부가 남아 있다가, 한동안 맞지 않으면 그만큼 저절로 회복한다 (원작 NPCInfo의 _regainhp_*) */
USTRUCT(BlueprintType)
struct FROPMonsterRegainData
{
    GENERATED_BODY()

    /* 잃은 체력 중 리게인으로 쌓이는 비율 (0~1). 0이면 리게인 없음 */
    UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float GainRatio = 0.f;

    /* 쌓일 수 있는 최대량 (최대 체력에 대한 비율, 0~1) */
    UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float MaxRatio = 0.f;

    /* 마지막으로 맞은 뒤 회복을 시작할 때까지의 시간(초) */
    UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0.0"))
    float RecoverDelay = 0.f;

    /* 회복 속도 (초당, 최대 체력에 대한 비율) */
    UPROPERTY(EditDefaultsOnly, meta = (ClampMin = "0.0"))
    float RecoverRatePerSecond = 0.f;
};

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

    /* 맞지 않으면 회복하는 체력 */
    UPROPERTY(EditDefaultsOnly)
    FROPMonsterRegainData Regain;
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