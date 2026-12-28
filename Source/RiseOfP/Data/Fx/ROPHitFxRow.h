// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include <Chaos/ChaosEngineInterface.h>
#include <Character/Defines/ROPHitEnums.h>
#include "ROPHitFxRow.generated.h"

class UNiagaraSystem;

/* 피격 FX가 어느 층인가 (원작 ELHitFXType). 한 번 맞으면 층마다 하나씩 겹쳐서 나온다 */
UENUM(BlueprintType)
enum class EROPHitFxType : uint8
{
    Base,           // 공격 종류(베기 / 타격 / 찌르기)·방어의 기본 섬광과 불티
    Physical,       // 맞은 쪽 재질(금속 / 살 / 나무 …)의 파편과 피
    Elemental,      // 속성(불 / 전기 / 산)
    Additional      // 사망·그로기·치명타처럼 덧붙는 것
};

/* 어떤 상황의 FX인가 (원작 ELHitFX_SecondaryType) */
UENUM(BlueprintType)
enum class EROPHitFxEvent : uint8
{
    NormalAttack,       // 그대로 맞음 : 공격 종류별 (Attribute = Slash / Strike / Pierce)
    Defence,            // 막음 (Attribute = Guard / PerfectGuard / FuryAttack / Parry)
    PhysicalNormal,     // 그대로 맞음 : 맞은 쪽 재질별 (Attribute = <재질>_<공격 종류>)
    PhysicalDead,       // 이 타격으로 죽음 (Attribute = <재질>)
    ElementalNormal,    // 속성 타격 (Attribute = Fire / Electric / Acid)
    ElementalDead,
    Special,            // Attribute = Critical / Paralyzation / Groggy / Counter …
    Fatal               // 처형
};

/* 맞은 쪽이 누구일 때의 행인가 (원작 ELFxVictimType) */
UENUM(BlueprintType)
enum class EROPHitFxVictim : uint8
{
    All,
    Player,
    NPC
};

/* 세기 한 단계에서 띄울 FX 한 벌 (원작 FX_VeryLight ~ FX_VeryHeavy 한 칸) */
USTRUCT(BlueprintType)
struct RISEOFP_API FROPHitFxEntry
{
    GENERATED_BODY()

    /* 띄울 시스템. 비어 있거나 아직 프로젝트에 없으면 아무것도 나오지 않는다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    TSoftObjectPtr<UNiagaraSystem> Niagara;

    /* 시스템의 User 변수에 넘길 값 (이름은 User. 없이). 시스템에 그 변수가 없으면 무시된다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    TMap<FName, float> ScalarParameters;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    TMap<FName, FLinearColor> ColorParameters;

    /* 맞은 캐릭터 메시의 이 소켓에 붙인다. None이면 맞은 위치에 놓는다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    FName SocketToAttach = NAME_None;
};

/*
 * 피격 FX 표의 한 줄 (원작 DataPackage/DataTable/HitFxTable, 182행)
 * "이 조건이면 이 FX" : 조건 = 층 + 상황 + 공격자 무기 재질 + 세부 이름 + 맞은 쪽 종류.
 * 세기 다섯 단계마다 FX 한 벌이 따로 있다. 조회는 UROPFxSubsystem.
 */
USTRUCT(BlueprintType)
struct RISEOFP_API FROPHitFxRow : public FTableRowBase
{
    GENERATED_BODY()

#pragma region [Condition]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    EROPHitFxType HitFxType = EROPHitFxType::Base;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    EROPHitFxEvent Event = EROPHitFxEvent::NormalAttack;

    /* 공격자 무기 날의 재질. Default = 재질을 가리지 않는 행 (원작 E_NONE) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    TEnumAsByte<EPhysicalSurface> AttackerSurface = SurfaceType_Default;

    /* 세부 이름 (원작 Attribute) : Slash, Metal_Slash, PerfectGuard, Groggy … */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    FName Attribute = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Condition")
    EROPHitFxVictim VictimType = EROPHitFxVictim::All;
#pragma endregion

#pragma region [Fx]
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx")
    FROPHitFxEntry FX_VeryLight;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx")
    FROPHitFxEntry FX_Light;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx")
    FROPHitFxEntry FX_Medium;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx")
    FROPHitFxEntry FX_Heavy;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fx")
    FROPHitFxEntry FX_VeryHeavy;
#pragma endregion

    /* 세기에 맞는 FX 한 벌 */
    const FROPHitFxEntry& GetEntry(EROPHitFxLevel Level) const
    {
        switch (Level)
        {
        case EROPHitFxLevel::VeryLight: return FX_VeryLight;
        case EROPHitFxLevel::Light:     return FX_Light;
        case EROPHitFxLevel::Heavy:     return FX_Heavy;
        case EROPHitFxLevel::VeryHeavy: return FX_VeryHeavy;
        default:                        return FX_Medium;
        }
    }

    /*
     * 세기에 맞는 칸이 비어 있으면 가장 가까운 채워진 칸을 준다 (하나도 없으면 nullptr).
     * 원작 표에는 세기 칸을 일부만 채운 행이 있다 (사망 FX는 Light 칸에만, 무기 전용 FX는 약한 몇 칸에만).
     * 빈 칸일 때의 원작 규칙은 코드라 모름 -> 가까운 칸을 쓰는 것은 추정
     */
    const FROPHitFxEntry* FindNearestEntry(EROPHitFxLevel Level) const
    {
        static const EROPHitFxLevel Levels[] = { EROPHitFxLevel::VeryLight, EROPHitFxLevel::Light, EROPHitFxLevel::Medium, EROPHitFxLevel::Heavy, EROPHitFxLevel::VeryHeavy };
        const int32 LevelCount = UE_ARRAY_COUNT(Levels);

        int32 WantedIndex = 2;
        for (int32 Index = 0; Index < LevelCount; ++Index)
        {
            if (Levels[Index] == Level)
            {
                WantedIndex = Index;
                break;
            }
        }

        for (int32 Offset = 0; Offset < LevelCount; ++Offset)
        {
            for (const int32 Index : { WantedIndex - Offset, WantedIndex + Offset })
            {
                if (Index >= 0 && Index < LevelCount && false == GetEntry(Levels[Index]).Niagara.IsNull())
                {
                    return &GetEntry(Levels[Index]);
                }
            }
        }

        return nullptr;
    }
};

/* 표에서 FX를 고를 때 넣는 조건 */
struct FROPHitFxQuery
{
    /* 그대로 맞았으면 NormalAttack, 막았으면 Defence. 그대로 맞은 경우 재질 층(PhysicalNormal)도 함께 고른다 */
    EROPHitFxEvent Event = EROPHitFxEvent::NormalAttack;

    /* 공격 종류 이름 (Slash / Strike / Pierce). Defence면 Guard / PerfectGuard / FuryAttack / Parry */
    FName AttackName = NAME_None;

    /* 맞은 쪽 재질 이름 (Metal / Skin …). 모르면 None -> 재질 층은 나오지 않는다 */
    FName VictimSurfaceName = NAME_None;

    EPhysicalSurface AttackerSurface = SurfaceType_Default;
    bool bVictimIsPlayer = false;
    EROPHitFxLevel Level = EROPHitFxLevel::Medium;

    /* 이 타격으로 죽었는가. 그대로 맞은 경우에만 본다 -> 사망 FX(PhysicalDead, Attribute = <재질>)를 덧붙인다 */
    bool bKilled = false;
};
