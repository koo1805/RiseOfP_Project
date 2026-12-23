// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DeveloperSettings.h>
#include <Chaos/ChaosEngineInterface.h>
#include "ROPFxSettings.generated.h"

class UNiagaraSystem;
class USoundBase;
class UROPMaterialVaryingData;
class UDataTable;
class UCameraShakeBase;

/*
 * 게임 전체가 공용으로 쓰는 연출 에셋 설정 (Project Settings > Game > RiseOfP FX).
 * 원작 FXSystemDataBP(ALFXSystemData)에 해당한다. 경로만 들고 있고, 쓰는 쪽이 필요할 때 불러온다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "RiseOfP FX"))
class RISEOFP_API UROPFxSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UROPFxSettings();

    virtual FName GetCategoryName() const override { return TEXT("Game"); }

public:
    /* 퓨리 공격 예고 : 몸 둘레의 불씨 (원작 FuryAttackParticle) */
    UPROPERTY(Config, EditAnywhere, Category = "FuryAttack")
    TSoftObjectPtr<UNiagaraSystem> FuryAttackParticle;

    /* 퓨리 공격 예고 : 경고음 (원작 FuryAttackSound) */
    UPROPERTY(Config, EditAnywhere, Category = "FuryAttack")
    TSoftObjectPtr<USoundBase> FuryAttackSound;

    /* 퓨리 공격 예고 : 몸이 붉게 빛나기 시작 (원작 MV_Mon_FuryAttack_01_LGS, 연결은 추정) */
    UPROPERTY(Config, EditAnywhere, Category = "FuryAttack")
    TSoftObjectPtr<UROPMaterialVaryingData> FuryAttackMaterialVaryingOn;

    /* 퓨리 공격 예고 : 붉은 빛이 꺼짐 (원작 MV_Mon_FuryAttack_02_LGS, 연결은 추정) */
    UPROPERTY(Config, EditAnywhere, Category = "FuryAttack")
    TSoftObjectPtr<UROPMaterialVaryingData> FuryAttackMaterialVaryingOff;

    /* 피격 FX 표 (행 = FROPHitFxRow). 로드한 표는 UROPFxSubsystem이 붙잡는다 */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPHitFxRow"))
    TSoftObjectPtr<UDataTable> HitFxTable;

    /* 피격 소리 표 (행 = FROPHitSoundRow). 로드한 표는 UROPFxSubsystem이 붙잡는다 */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPHitSoundRow"))
    TSoftObjectPtr<UDataTable> HitSoundTable;

    /*
     * 무기 전용 피격 FX 표 (행 = FROPHitFxRow, 행 이름 = 히트 데이터 행 이름).
     * 원작 ObjectManagementSystemDataBP의 WeaponCustomHitFxData / SlaveArmCustomHitFxData : 특정 타격(페이블 아츠 등)에만 덧붙는 FX
     */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPHitFxRow"))
    TSoftObjectPtr<UDataTable> CustomHitFxTable;

    /* 무기 전용 피격 소리 표 (행 = FROPHitSoundRow, 행 이름 = 히트 데이터 행 이름). 원작 WeaponCustomHitSFxData / SlaveArmCustomHitSFxData : 그 타격의 피격 소리를 대신한다 */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPHitSoundRow"))
    TSoftObjectPtr<UDataTable> CustomHitSoundTable;

    /* 피직스 머티리얼 표면 -> 피격 FX 표의 재질 이름 (원작 Attribute 앞부분 : Metal_Slash 의 Metal). 여기에 없는 표면은 재질 층 FX가 나오지 않는다 */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TMap<TEnumAsByte<EPhysicalSurface>, FName> HitFxSurfaceNames;

    /*
     * 퍼펙트 가드 소리 : 막은 쪽 무기(없으면 몸)의 재질에 맞는 행이 없을 때 대신 쓰는 재질.
     * 원작 표의 퍼펙트 가드 행은 금속 / 나무 / 결정 / 카커스 살뿐이라, 그 밖의 재질(탄소 몸 등)은 이 재질의 소리를 낸다 (원작에 없는 보정)
     */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TEnumAsByte<EPhysicalSurface> PerfectGuardFallbackSurface = SurfaceType13;

    /* 퍼펙트 가드에 성공한 본인 화면의 카메라 흔들림 (원작 피격 표에는 흔들림 칸이 없다) */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TSoftClassPtr<UCameraShakeBase> PerfectGuardCameraShake;

    /* 퓨리 공격을 퍼펙트 가드로 막은 본인 화면의 카메라 흔들림 */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TSoftClassPtr<UCameraShakeBase> PerfectGuardFuryCameraShake;

    /* 일반 가드로 막은 본인 화면의 카메라 흔들림 (원작 CameraShakeTable Guard_Normal / Guard_Strong / Guard_Break) */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TSoftClassPtr<UCameraShakeBase> GuardCameraShake;

    /* 강한 공격(Strong / Heavy)을 막았을 때. 원작 표에 Heavy용이 없어 Strong을 같이 쓴다 (추정) */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TSoftClassPtr<UCameraShakeBase> GuardStrongCameraShake;

    /* 가드가 깨졌을 때 */
    UPROPERTY(Config, EditAnywhere, Category = "HitFx")
    TSoftClassPtr<UCameraShakeBase> GuardBreakCameraShake;
};
