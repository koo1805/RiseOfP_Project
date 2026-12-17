// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPSwingSoundTypes.generated.h"

class USoundBase;

/* 원작 ELSkillMotionType : 휘두름 소리 노티파이(Swing SFX)가 무기 소리 표에서 어느 동작의 소리를 고를지 */
UENUM(BlueprintType)
enum class EROPSkillMotionType : uint8
{
    Swing,
    Thrust,
    WeaponOn,
    WeaponOff,
};

/* 원작 SwingSFXTable 의 다섯 칸 (SFX_VeryLight ~ SFX_VeryHeavy). 어느 칸을 쓸지는 원작 C++ 로직이라 모른다 → 노티파이마다 지정 */
UENUM(BlueprintType)
enum class EROPSwingSoundWeight : uint8
{
    VeryLight,
    Light,
    Medium,
    Heavy,
    VeryHeavy,
};

/* 한 동작(휘두르기 / 찌르기 등)의 굵기별 소리 = 원작 SwingSFXTable 한 행 */
USTRUCT(BlueprintType)
struct FROPSwingSoundSet
{
    GENERATED_BODY()

public:
    /* 원하는 굵기의 소리. 비어 있으면 가까운 굵기(가벼운 쪽 먼저)로 대신한다. 전부 비어 있으면 nullptr */
    USoundBase* GetSound(EROPSwingSoundWeight Weight) const;

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSound")
    TObjectPtr<USoundBase> VeryLight;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSound")
    TObjectPtr<USoundBase> Light;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSound")
    TObjectPtr<USoundBase> Medium;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSound")
    TObjectPtr<USoundBase> Heavy;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SwingSound")
    TObjectPtr<USoundBase> VeryHeavy;
};
