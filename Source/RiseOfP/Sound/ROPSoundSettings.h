// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DeveloperSettings.h>
#include "ROPSoundSettings.generated.h"

class UDataTable;

/* 소리 설정 (Project Settings > Game > RiseOfP Sound). 어떤 표를 쓸지(경로)와 값만 정한다. 불러온 표는 UROPSoundSubsystem이 든다 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "RiseOfP Sound"))
class RISEOFP_API UROPSoundSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UROPSoundSettings();

    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    /* 배경 음악 표 (행 = FROPBGMRow, 행 이름 = 곡 이름). 원작 BGMSoundTable */
    UPROPERTY(Config, EditAnywhere, Category = "BGM", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPBGMRow"))
    TSoftObjectPtr<UDataTable> BGMTable;

    /* 배경 음악이 자동으로 바뀔 때(맵 기본 곡 ↔ 보스 음악, 페이즈 전환) 새 곡이 커지는 시간 / 틀던 곡이 사라지는 시간 (초) */
    UPROPERTY(Config, EditAnywhere, Category = "BGM", meta = (ClampMin = "0.0", Units = "Seconds"))
    float AutoFadeInTime = 0.f;

    UPROPERTY(Config, EditAnywhere, Category = "BGM", meta = (ClampMin = "0.0", Units = "Seconds"))
    float AutoFadeOutTime = 2.f;

    /* 보스 대사 표 (행 = FROPBossMonologueRow, 행 이름 = 대사 묶음 이름) */
    UPROPERTY(Config, EditAnywhere, Category = "Monologue", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPBossMonologueRow"))
    TSoftObjectPtr<UDataTable> BossMonologueTable;
};
