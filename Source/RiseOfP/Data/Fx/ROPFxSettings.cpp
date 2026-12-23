// Fill out your copyright notice in the Description page of Project Settings.

#include "Data/Fx/ROPFxSettings.h"
#include <NiagaraSystem.h>
#include <Sound/SoundBase.h>
#include <Data/MaterialVarying/ROPMaterialVaryingData.h>
#include <Engine/DataTable.h>
#include <Camera/CameraShakeBase.h>

UROPFxSettings::UROPFxSettings()
{
    /* 원작 FXSystemDataBP 값과 같은 경로 */
    FuryAttackParticle = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/ArtAsset/FX/03_Monster/0_Com/NS_FuryAttack_01_LGS.NS_FuryAttack_01_LGS")));
    FuryAttackSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/SD/SoundCue/SoundEffect/PC/Skill/Hit/SE_PC_SK_Hit_Preview_Cue.SE_PC_SK_Hit_Preview_Cue")));
    FuryAttackMaterialVaryingOn = TSoftObjectPtr<UROPMaterialVaryingData>(FSoftObjectPath(TEXT("/Game/ArtAsset/FX/09_Resource/Material_Varying/MV_Mon_FuryAttack_01_LGS.MV_Mon_FuryAttack_01_LGS")));
    FuryAttackMaterialVaryingOff = TSoftObjectPtr<UROPMaterialVaryingData>(FSoftObjectPath(TEXT("/Game/ArtAsset/FX/09_Resource/Material_Varying/MV_Mon_FuryAttack_02_LGS.MV_Mon_FuryAttack_02_LGS")));

    HitFxTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_HitFx.DT_HitFx")));
    HitSoundTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_HitSound.DT_HitSound")));
    CustomHitFxTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_HitFx_Custom.DT_HitFx_Custom")));
    CustomHitSoundTable = TSoftObjectPtr<UDataTable>(FSoftObjectPath(TEXT("/Game/Data/Table/DT_HitSound_Custom.DT_HitSound_Custom")));
    PerfectGuardCameraShake = TSoftClassPtr<UCameraShakeBase>(FSoftObjectPath(TEXT("/Game/Blueprints/CombatBP/CameraShake/BP_Shake_PerfectGuard.BP_Shake_PerfectGuard_C")));
    PerfectGuardFuryCameraShake = TSoftClassPtr<UCameraShakeBase>(FSoftObjectPath(TEXT("/Game/Blueprints/CombatBP/CameraShake/BP_Shake_PerfectGuard_Fury.BP_Shake_PerfectGuard_Fury_C")));
    GuardCameraShake = TSoftClassPtr<UCameraShakeBase>(FSoftObjectPath(TEXT("/Game/Blueprints/CombatBP/CameraShake/BP_Shake_Guard_Normal.BP_Shake_Guard_Normal_C")));
    GuardStrongCameraShake = TSoftClassPtr<UCameraShakeBase>(FSoftObjectPath(TEXT("/Game/Blueprints/CombatBP/CameraShake/BP_Shake_Guard_Strong.BP_Shake_Guard_Strong_C")));
    GuardBreakCameraShake = TSoftClassPtr<UCameraShakeBase>(FSoftObjectPath(TEXT("/Game/Blueprints/CombatBP/CameraShake/BP_Shake_Guard_Break.BP_Shake_Guard_Break_C")));

    /* 프로젝트 표면 번호는 원작과 같다 (DefaultEngine.ini PhysicsSettings) */
    HitFxSurfaceNames.Add(SurfaceType10, TEXT("Skin"));
    HitFxSurfaceNames.Add(SurfaceType11, TEXT("Plastic"));
    HitFxSurfaceNames.Add(SurfaceType12, TEXT("Crystal"));
    HitFxSurfaceNames.Add(SurfaceType13, TEXT("Metal"));
    HitFxSurfaceNames.Add(SurfaceType15, TEXT("Wood"));
    HitFxSurfaceNames.Add(SurfaceType17, TEXT("CarcassSkin"));
    HitFxSurfaceNames.Add(SurfaceType20, TEXT("Carbon"));
    HitFxSurfaceNames.Add(SurfaceType25, TEXT("Ice"));
}
