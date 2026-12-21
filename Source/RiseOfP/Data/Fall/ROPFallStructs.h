// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Engine/DataTable.h>
#include "ROPFallStructs.generated.h"

/*
 * 낙하 피해 테이블 행. 원작 FallingHeightDamageInfo(_falling_height, _fall_height_dmg_ratio) 대응
 * (/Game/Data/Table/FallingHeightDamageTable).
 * 떨어진 높이가 Height 이상인 행 중 가장 높은 행의 DamageRatio를 쓴다 (행 사이는 보간하지 않는다).
 * 원작 값은 만분율(10000 = 최대 체력 전부)이고 여기서는 비율(1 = 최대 체력 전부)로 옮겼다.
 */
USTRUCT(BlueprintType)
struct RISEOFP_API FROPFallDamageRow : public FTableRowBase
{
    GENERATED_BODY()

public:
    /* 떨어진 높이 (cm) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall Damage", meta = (ClampMin = "0.0"))
    float Height = 0.f;

    /* 최대 체력 대비 피해 비율 (1 = 최대 체력 전부) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall Damage", meta = (ClampMin = "0.0"))
    float DamageRatio = 0.f;
};
