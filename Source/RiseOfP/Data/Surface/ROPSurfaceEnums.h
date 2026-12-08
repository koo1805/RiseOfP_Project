// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "ROPSurfaceEnums.generated.h"

/* 표면 사운드/이펙트를 고르는 조건. 원작 ELPhysicalSurfaceFXConditionType 대응. */
UENUM(BlueprintType)
enum class EROPSurfaceFXCondition : uint8
{
    Default,
    WaterVolume,    // 물 볼륨 안에 있을 때
};

/* 같은 이벤트라도 캐릭터 종류별로 다른 소리를 쓸 때의 구분. 원작 CharacterSoundType 대응. */
UENUM(BlueprintType)
enum class EROPCharacterSoundType : uint8
{
    None,
    Stalker,
};
