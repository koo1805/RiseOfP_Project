// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <Curves/CurveFloat.h>
#include <Curves/CurveLinearColor.h>
#include "ROPMaterialVaryingData.generated.h"

class UMaterialInterface;

/* 원작 ELMeshSelectionType 중 머티리얼 연출이 쓰는 값. 원작에서 값이 없는 것(클래스 기본값)은 All로 본다 (추정) */
UENUM(BlueprintType)
enum class EROPMaterialVaryingTarget : uint8
{
    /* 몸 + 몸에 붙은 메시 + 장비 메시 전부 */
    All,
    /* 몸 + 몸에 붙은 메시 (머리카락·얼굴 등) */
    Character,
    /* 몸 메시만 */
    Body,
    /* 오른손(주 무기) / 왼손(보조 무기) 장비 액터의 메시 전부 */
    Weapon_R,
    Weapon_L,
    /* 오른손 무기의 날 / 손잡이 메시 */
    Blade_R,
    Handle_R,
    /* 분신 메시 (원작 Body_CopyMesh) */
    CopyMesh,
};

/* 스칼라 파라미터 하나 : 커브에 키가 있으면 커브, 없으면 Value */
USTRUCT(BlueprintType)
struct FROPMaterialVaryingScalar
{
    GENERATED_BODY()

public:
    float Evaluate(float Time) const;

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    FName ParameterName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    float Value = 0.f;

    /* 시간 = 구간 시작부터의 초 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    FRuntimeFloatCurve CurveValue;
};

/* 색 파라미터 하나 : 채널마다 커브에 키가 있으면 커브, 없으면 Value의 그 채널 */
USTRUCT(BlueprintType)
struct FROPMaterialVaryingColor
{
    GENERATED_BODY()

public:
    FLinearColor Evaluate(float Time) const;

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    FName ParameterName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    FLinearColor Value = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    FRuntimeCurveLinearColor CurveValue;
};

/*
 * 캐릭터 머티리얼 연출 데이터 (원작 LMaterialVarying, ArtAsset/FX/09_Resource/Material_Varying/MV_*)
 *
 * 구간 동안 대상 메시의 머티리얼 파라미터를 커브로 바꾼다 (회복 아이템·페이블아츠의 몸 윤곽 빛남 등).
 * 필드 이름은 원작과 같다. Material Varying (ROP) 노티파이가 가리키고, UROPMaterialVaryingComponent가 재생한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPMaterialVaryingData : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    TArray<FROPMaterialVaryingScalar> ScalarValues;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    TArray<FROPMaterialVaryingColor> ColorValues;

    /* 비어 있지 않으면 이 이름의 슬롯에만 적용 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    TArray<FName> MaterialSlotNames;

    /* 원작 값만 보관 (데칼·FX 머티리얼 대상용으로 보임, 아직 쓰지 않는다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    TArray<TObjectPtr<UMaterialInterface>> BaseMaterials;

    /* 커브 시간 배율 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "MaterialVarying")
    float TimeScale = 1.f;
};
