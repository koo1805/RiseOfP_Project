// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include <GameplayTagContainer.h>
#include <Animation/BoneReference.h>
#include <Interfaces/Interface_BoneReferenceSkeletonProvider.h>
#include "ROPHitZoneData.generated.h"

class USkinnedMeshComponent;
class USkeleton;
class IPropertyHandle;

/**
 *
 */

USTRUCT(BlueprintType)
struct FROPHitZone
{
    GENERATED_BODY()

public:
    /*  데미지 타입에 대한 저항 배율 -> 기본 1.0배
        판정할 Bone에 설정한 Tag가 없으면 부모Bone의 Tag를 찾음 -> Bone마다 Tag붙일 필요없이 부모 Bone에만 Tag를 설정하면 하위 Bone까지 적용
        태그 여러개가 일치하면 가장 깊은 계층에 있는 Bone의 Tag를 사용    */
    float GetResistance(const FGameplayTag& DamageType) const;

public:
    // 에디터 목록에 보일 이름
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone")
    FName HitZoneName;

    // 부위 태그 -> HitZone 계열의 태그만 선택 가능
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone", meta = (Categories = "HitZone"))
    FGameplayTag HitZoneTag;

    /*  판정할 Bone -> Hurtbox 판정 결과의 BoneName으로 찾음
        목록에 없는 Bone은 부모 Bone을 따라 올라감 (예시 : UpperArm만 넣어도 하위 Forearm.Hand도 같이 들어옴)   */
    UPROPERTY(EditAnywhere, Category = "HitZone")
    TArray<FBoneReference> Bones;

    // 데미지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone|Multiplier", meta = (ClampMin = "0.0"))
    float DamageMultiplier = 1.0f;

    // 그로기 게이지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone|Multiplier", meta = (ClampMin = "0.0"))
    float GroggyMultiplier = 1.0f;

    // 약점 여부 플래그
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone")
    uint8 bWeakPoint : 1 = false;

    // 단단함 : 공격한 무기의 RepulseLevel보다 크면 공격자가 튕김 (0 = 튕기지 않음)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone", meta = (ClampMin = "0"))
    int32 RepulseLevel = 0;

    // 데미지 타입 저항 배율 태그 -> (Slash 0.5 / Fire 1.2 등등)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone|Resistance", meta = (Categories = "Damage.Type", ForceInlineRow))
    TMap<FGameplayTag, float> Resistances;

    // 부위 파괴 사용 여부 플래그
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone|Break")
    uint8 bBreakable : 1 = false;

    // 부위 체력 (파괴까지 받아야 하는 데미지) -> 실제 남은 체력은 여기 말고 캐릭터 본인이 가지고 있어야함
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone|Break", meta = (ClampMin = "0.0", EditCondition = "bBreakable"))
    float PartHealth = 0.0f;

    // 파괴된 다음의 적용할 데미지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitZone|Break", meta = (ClampMin = "0.0", EditCondition = "bBreakable"))
    float BrokenDamageMultiplier = 1.0f;
};

/*  히트존 데이터
    판정용 PhysicsAsset을 사용하든 기존 Mesh의 PhysicsAsset을 사용하든 Bone이름을 기준으로 적용

    Bone 찾는 순서
    1. 판정 결과의 Bone이 있으면 해당 부위
    2. 없으면 부모Bone을 따라가며 1을 반복
    3. 끝까지 없으면 Default

    부위 파괴
    - 남은 체력은 여기에 없음
    - 캐릭터 본인이 가지고 있어야 함
    - 파괴 가능 수치만 존재      */

UCLASS(BlueprintType)
class RISEOFP_API UROPHitZoneData : public UDataAsset, public IBoneReferenceSkeletonProvider
{
	GENERATED_BODY()
	
public:
    /*  Bone 이름으로 부위를 찾음->못 찾으면 Default 값
        Mesh를 넘기면 목록에 없는 Bone은 부모 Bone을 따라 올라가며 찾음
        OutHitZoneIndex: HitZone 배열의 인덱스 / Default = INDEX_NONE | 부위 파괴 상태 키로 사용    */
    const FROPHitZone& ResolveHitZone(const FName& BoneName, const USkinnedMeshComponent* Mesh = nullptr, int32* OutHitZoneIndex = nullptr) const;

    // Bone이 직접 들어있는 부위의 인덱스 -> 없으면 INDEX_NONE
    int32 FindHitZoneIndexByBone(const FName& BoneName) const;

    // 인덱스로 부위 반환 함수
    const FROPHitZone& GetHitZone(int32 HitZoneIndex) const;

public:
    // 부위 목록 -> 배열 순서가 부위 인덱스
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitZone", meta = (TitleProperty = HitZoneName))
    TArray<FROPHitZone> HitZones;

    // 어느 부위에도 속하지 않는 Bone에 사용하는 기본 값
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitZone")
    FROPHitZone DefaultHitZone;

#pragma region[Editor Verification]
public:
#if WITH_EDITOR
    // Bone 중복, 빈 부위, 부위 체력, 검증용 스켈레톤에 없는 Bone 등을 검사
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

#if WITH_EDITORONLY_DATA
    // 에디터 검증용 스켈레톤 -> 지정하면 Bones의 이름이 해당 스켈레톤에 있는지 검사
    // 먼저 지정해야 Bones에서 Bone을 고를 수 있음
    UPROPERTY(EditDefaultsOnly, Category = "Validation")
    TSoftObjectPtr<USkeleton> ValidationSkeleton;
#endif

public:
    // FBoneReference 선택창이 본 목록을 만들 때 사용할 스켈레톤 (ValidationSkeleton)
    virtual USkeleton* GetSkeleton(bool& bInvalidSkeletonIsError, const IPropertyHandle* PropertyHandle) override;

#pragma endregion
};
