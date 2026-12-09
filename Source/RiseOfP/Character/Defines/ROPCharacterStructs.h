// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPCharacterStructs.generated.h"

class UAnimMontage;

/**
 * 이동 몽타주 복제 정보
 */
USTRUCT()
struct FROPMoveMontageRepInfo
{
    GENERATED_BODY()

public:
    /* 재생 중인 이동 몽타주 (nullptr = 이동 몽타주 없음) */
    UPROPERTY()
    TObjectPtr<UAnimMontage> Montage = nullptr;

    UPROPERTY()
    float PlayRate = 1.f;

    /* 멈출 때 블렌드 아웃 시간 (음수 = 몽타주 설정) */
    UPROPERTY()
    float StopBlendOutTime = -1.f;

    /* 오프닝 몽타주 섹션 이름 */
    UPROPERTY()
    FName OpeningSection;

public:
    void Reset();
};