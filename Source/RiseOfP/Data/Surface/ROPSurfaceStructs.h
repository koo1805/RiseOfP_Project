// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Engine/DataTable.h>
#include <Chaos/ChaosEngineInterface.h>
#include <Curves/CurveFloat.h>
#include "Data/Surface/ROPSurfaceEnums.h"
#include "ROPSurfaceStructs.generated.h"

class USoundBase;

/*
 * 표면별 사운드 테이블 행. 원작 LPhysicalSurfaceSoundRow 대응(테이블 /Game/Data/Table/PhysicalSurfaceSDTable, 원작 경로는 /Game/DataPackage/DataTable).
 * 이벤트 이름(발소리 fs_pinocchio, Pino_Dash 등) + 밟은 표면 + 조건 + 캐릭터 사운드 타입으로 재생할 사운드를 고른다.
 * 원작 표면 enum(E_STONE 등)은 엔진 EPhysicalSurface(SurfaceType1~31, DefaultEngine.ini에 같은 이름)로 바꿨다. 원작 E_NONE = SurfaceType_Default.
 */
USTRUCT(BlueprintType)
struct RISEOFP_API FROPPhysicalSurfaceSoundRow : public FTableRowBase
{
    GENERATED_BODY()

public:
    /* 노티파이가 보내는 이벤트 이름 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
    FName EventName;

    /* 밟은 표면 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
    TEnumAsByte<EPhysicalSurface> MaterialType = SurfaceType_Default;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
    EROPSurfaceFXCondition Condition = EROPSurfaceFXCondition::Default;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
    EROPCharacterSoundType CharacterSoundType = EROPCharacterSoundType::None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TSoftObjectPtr<USoundBase> Sound;

    /* 켜면 VolumeCurve(입력 = 캐릭터 속도로 추정)를 볼륨에 곱한다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    bool bUseCurve = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    FRuntimeFloatCurve VolumeCurve;

    /* 원작 값 보존용(사용하지 않음) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Original")
    bool IsDLC_Resources = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Original")
    bool Preload = false;
};
