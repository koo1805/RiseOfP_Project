// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Engine/DeveloperSettings.h>
#include <Chaos/ChaosEngineInterface.h>
#include "Data/Surface/ROPSurfaceEnums.h"
#include "ROPSurfaceSettings.generated.h"

class UDataTable;
struct FROPPhysicalSurfaceSoundRow;

/* 표면 데이터 설정(Project Settings > Game > RiseOfP Surface). */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "RiseOfP Surface"))
class RISEOFP_API UROPSurfaceSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UROPSurfaceSettings();

    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    /* 표면 사운드 테이블(행 구조체 FROPPhysicalSurfaceSoundRow) */
    UPROPERTY(Config, EditAnywhere, Category = "Sound", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPPhysicalSurfaceSoundRow"))
    TSoftObjectPtr<UDataTable> SurfaceSoundTable;

    /* 바닥 표면을 찾는 트레이스 채널. 원작은 LIK(LIKOnly 카펫·러그도 맞음)로 추정 → GameTraceChannel1 = LIK */
    UPROPERTY(Config, EditAnywhere, Category = "Trace")
    TEnumAsByte<ECollisionChannel> GroundTraceChannel = ECC_GameTraceChannel1;

    /* 피 웅덩이 등 유체 판만 막는 채널(원작 FluidTrace, 기본 응답 Ignore) → GameTraceChannel2 = FluidTrace */
    UPROPERTY(Config, EditAnywhere, Category = "Trace")
    TEnumAsByte<ECollisionChannel> FluidTraceChannel = ECC_GameTraceChannel2;

    /*
     * 이벤트 + 표면 + 조건 + 캐릭터 타입으로 행을 찾는다.
     * 없으면 조건 Default → 표면 SurfaceType_Default(원작 E_NONE) 순으로 대체한다.
     */
    static const FROPPhysicalSurfaceSoundRow* FindSoundRow(FName EventName, EPhysicalSurface Surface,
        EROPSurfaceFXCondition Condition, EROPCharacterSoundType CharacterType);

private:
    static uint64 MakeKey(FName EventName, EPhysicalSurface Surface, EROPSurfaceFXCondition Condition, EROPCharacterSoundType CharacterType);
};
