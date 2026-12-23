// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include <Chaos/ChaosEngineInterface.h>
#include <Character/Defines/ROPHitEnums.h>
#include <Data/Fx/ROPHitFxRow.h>
#include "ROPHitSoundRow.generated.h"

class USoundBase;

/* 피격 소리가 어떤 상황의 것인가 (원작 ELHitSound_SecondaryType. 원작 HitSoundType은 이 값으로 정해져서 따로 두지 않는다) */
UENUM(BlueprintType)
enum class EROPHitSoundEvent : uint8
{
    NormalAttack,           // 그대로 맞음 (Attribute = Slash / Strike / Pierce)
    ElementAttack,          // 속성 타격 (Attribute = Fire / Electric / Acid)
    Fatal,                  // 처형 (Attribute = Fatal / Fatal_End)
    PhysicalGuard,          // 가드 (Attribute 없음)
    ElementGuard,           // 속성 공격을 가드 (Attribute = Fire / Electric / Acid)
    PhysicalPerfectGuard,   // 퍼펙트 가드 (Attribute 없음 / FuryAttack)
    ElementPerfectGuard,
    GuardParry,
    DashParry,
    GuardBreak,
    WeaponBreak,
    Paralyzation,           // 그로기
    Dead,
    Critical,
    Counter
};

/*
 * 피격 소리 표의 한 줄 (원작 DataPackage/DataTable/HitSFXTable, 437행)
 * "이 조건이면 이 소리" : 조건 = 상황 + 세부 이름 + 공격자 무기 재질 + 맞은 재질 + 맞은 쪽 종류.
 * 한 번 맞으면 소리는 하나만 난다 (FX처럼 층으로 겹치지 않는다). 세기 다섯 단계마다 소리가 따로 있다. 조회는 UROPFxSubsystem.
 */
USTRUCT(BlueprintType)
struct RISEOFP_API FROPHitSoundRow : public FTableRowBase
{
    GENERATED_BODY()

#pragma region [Condition]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    EROPHitSoundEvent Event = EROPHitSoundEvent::NormalAttack;

    /* 세부 이름 (원작 Attribute) : Slash, Fire, FuryAttack … 없으면 None */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    FName Attribute = NAME_None;

    /* 공격자 무기의 재질 (원작 AttackerMaterial). Default = 무기가 없거나 재질을 가리지 않는 행 (원작 E_NONE) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    TEnumAsByte<EPhysicalSurface> AttackerSurface = SurfaceType_Default;

    /*
     * 맞은 재질 (원작 Material). Default = 재질을 가리지 않는 행 (원작 E_NONE)
     * 그대로 맞음 : 맞은 캐릭터 몸의 재질
     * 가드·퍼펙트 가드 : 공격을 받아 낸 것의 재질 = 막은 쪽 무기, 무기가 없으면 막은 쪽 몸 (원작 행 구성으로 본 추정)
     */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    TEnumAsByte<EPhysicalSurface> Surface = SurfaceType_Default;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    EROPHitFxVictim VictimType = EROPHitFxVictim::All;
#pragma endregion

#pragma region [Sound]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TSoftObjectPtr<USoundBase> SFX_VeryLight;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TSoftObjectPtr<USoundBase> SFX_Light;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TSoftObjectPtr<USoundBase> SFX_Medium;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TSoftObjectPtr<USoundBase> SFX_Heavy;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TSoftObjectPtr<USoundBase> SFX_VeryHeavy;
#pragma endregion

    /* 세기에 맞는 소리 */
    const TSoftObjectPtr<USoundBase>& GetSound(EROPHitFxLevel Level) const
    {
        switch (Level)
        {
        case EROPHitFxLevel::VeryLight: return SFX_VeryLight;
        case EROPHitFxLevel::Light:     return SFX_Light;
        case EROPHitFxLevel::Heavy:     return SFX_Heavy;
        case EROPHitFxLevel::VeryHeavy: return SFX_VeryHeavy;
        default:                        return SFX_Medium;
        }
    }
};

/* 표에서 소리를 고를 때 넣는 조건 */
struct FROPHitSoundQuery
{
    EROPHitSoundEvent Event = EROPHitSoundEvent::NormalAttack;

    /* 세부 이름 (Slash / Strike / Pierce …). 가드는 None */
    FName Attribute = NAME_None;

    /* 공격자 무기 재질. 무기가 없으면 Default */
    EPhysicalSurface AttackerSurface = SurfaceType_Default;

    /* 맞은 재질 (FROPHitSoundRow::Surface 설명 참고). 모르면 Default */
    EPhysicalSurface Surface = SurfaceType_Default;

    bool bVictimIsPlayer = false;
    EROPHitFxLevel Level = EROPHitFxLevel::Medium;
};
