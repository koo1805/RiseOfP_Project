// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <GameplayTagContainer.h>
#include "ROPPlayerStat.generated.h"

class UGameplayEffect;

/**
 * 플레이어 캐릭터의 기본 스탯을 정의하는 데이터 에셋.
 */
UCLASS()
class RISEOFP_API UROPPlayerStat : public UDataAsset
{
	GENERATED_BODY()
	
public:
    UPROPERTY(EditDefaultsOnly, Category = "Effects")
    TSubclassOf<UGameplayEffect> InitStatGameplayEffect;

    UPROPERTY(EditDefaultsOnly, meta = (Categories = "Data.Stat"))
    TMap<FGameplayTag, float> StatValues;

public:
    bool IsValid() const;
};
