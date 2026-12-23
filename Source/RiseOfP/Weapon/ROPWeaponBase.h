// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include <Animation/Defines/ROPSwingSoundTypes.h>
#include <Chaos/ChaosEngineInterface.h>
#include "ROPWeaponBase.generated.h"

class USceneComponent;
class USkeletalMeshComponent;
class UCapsuleComponent;
class USoundBase;
class UPhysicalMaterial;

/**
 * 무기 액터 베이스 클래스 (원작 ALWeapon / BP_Weapon_Base 대응)
 *
 * 캐릭터와 별도의 액터로 스폰되어 캐릭터 메시의 소켓에 붙는다.
 * 구성(원작 컴포넌트 이름 유지): 손잡이 메시 + 날 메시, 판정용 캡슐 2개.
 *  - 액터 원점 = 손잡이 메시의 HandleSocketName(Handle_Position) 소켓 위치 (캐릭터 소켓에 그대로 붙이면 된다)
 *  - 날 메시는 손잡이 메시의 BladeAttachSocketName(AttachPoint_Blade) 소켓에 붙고,
 *    날 메시의 HandleAttachSocketName(AttachPoint_Handle) 소켓이 그 위치에 오도록 맞춘다.
 * 원작의 무기 파손(부서진 날 / 파편 메시)은 구현 대상이 아니라서 넣지 않았다.
 * 판정(충돌 처리)은 아직 없다. 캡슐은 모양만 있고 콜리전은 꺼져 있다.
 */
UCLASS(Abstract)
class RISEOFP_API AROPWeaponBase : public AActor
{
	GENERATED_BODY()

public:
    AROPWeaponBase();

#pragma region[Parent Functions Override]
public:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;
#pragma endregion

#pragma region[Member Functions]
public:
    USkeletalMeshComponent* GetHandleMeshComponent() const { return HandleMeshComponent; }
    USkeletalMeshComponent* GetBladeMeshComponent() const { return BladeMeshComponent; }

    /* 판정 캡슐 (콜리전은 꺼져있고 모양 데이터만 받아 사용) */
    UCapsuleComponent* GetHandleCollisionComponent() const { return HandleCollisionComponent; }
    UCapsuleComponent* GetBladeCollisionComponent() const { return BladeCollisionComponent; }

    /* 동작 종류·굵기에 맞는 휘두름 소리 (Swing SFX 노티파이가 사용). 없으면 nullptr */
    USoundBase* FindSwingSound(EROPSkillMotionType MotionType, EROPSwingSoundWeight Weight) const;

    /* 휘두름 소리를 붙일 컴포넌트와 소켓. 날 → 손잡이 순으로 SwingSoundSocketName 소켓이 있는 메시, 없으면 메시가 있는 날 / 손잡이 원점 */
    USceneComponent* GetSwingSoundAttachComponent(FName& OutSocketName) const;

    /* 이 무기의 재질 표면 (피격 소리·FX 표의 공격자 재질). 지정하지 않았으면 SurfaceType_Default */
    EPhysicalSurface GetWeaponSurfaceType() const;

protected:
    /* 손잡이 / 날 메시를 소켓 기준으로 조립 (OnConstruction에서 호출) */
    void SnapMeshAttachment();

    /* 손잡이 메시의 장식 본(줄 등)을 피직스 에셋으로 물리 시뮬레이션 시작 (BeginPlay에서 호출, 데디케이티드 서버 제외) */
    void StartHandleDecorationPhysics();
#pragma endregion

protected:
    /* 소켓 기준으로 손잡이 / 날 메시 위치를 자동으로 맞출지 여부 (원작 bSnapMeshAttachment). 끄면 BP에서 지정한 위치 그대로 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attachment")
    bool bSnapMeshAttachment = true;

    /* 손잡이 메시에서 캐릭터가 쥐는 위치의 소켓. 이 소켓이 액터 원점에 오도록 손잡이를 놓는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attachment")
    FName HandleSocketName = TEXT("Handle_Position");

    /* 손잡이 메시에서 날이 붙는 위치의 소켓 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attachment")
    FName BladeAttachSocketName = TEXT("AttachPoint_Blade");

    /* 날 메시에서 손잡이와 맞닿는 위치의 소켓 */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attachment")
    FName HandleAttachSocketName = TEXT("AttachPoint_Handle");

    /* 날 메시가 손잡이 메시의 포즈를 따라갈지 여부 (손잡이와 날이 같은 스켈레톤일 때. 켜면 날은 소켓 맞춤 없이 손잡이 원점에 붙는다) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Attachment")
    bool bBladeFollowsHandlePose = false;

    /*
     * 손잡이 메시에서 물리로 늘어지는 장식의 시작 본 (예: 장미검 줄 BN_Rope_01). 비우면 물리 시뮬레이션을 하지 않는다.
     * 이 본과 그 아래 본의 피직스 에셋 바디만 시뮬레이션하고, 나머지 바디(손잡이)는 그대로 손을 따라간다.
     * 원작은 손잡이 메시의 피직스 에셋(손잡이 Kinematic + 장식 Simulated)으로 처리한다.
     * 보이는 연출 전용이라 각 머신이 따로 계산하고 복제하지 않는다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Physics")
    FName HandleDecorationPhysicsBoneName = NAME_None;

    /*
     * 동작 종류별 휘두름 소리 (원작 SwingSFXTable / SwingSFX_NPC_Table 의 이 무기 행들).
     * 몽타주의 Swing SFX 노티파이가 캐릭터가 든 무기 액터의 이 표에서 고른다. 비우면 휘두름 소리 없음
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Sound")
    TMap<EROPSkillMotionType, FROPSwingSoundSet> SwingSounds;

    /* 휘두름 소리를 붙일 무기 메시 소켓 (날 메시에서 먼저 찾는다) */
    UPROPERTY(EditDefaultsOnly, Category = "Weapon|Sound")
    FName SwingSoundSocketName = TEXT("Weapon_Spark");

    /*
     * 이 무기의 재질 (원작 무기 BP의 날 메시 BladeMeshComponent의 PhysMaterialOverride : PM_Metal / PM_Wood / PM_Crystal).
     * 이 무기로 때리거나 막힐 때 나는 소리·FX를 표에서 고르는 데 쓴다. 비우면 재질을 가리지 않는 행을 쓴다.
     * 날 메시가 없는 무기도 있고 무기 메시는 콜리전을 쓰지 않아서 메시 값이 아니라 액터 값으로 둔다.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon|Material")
    TObjectPtr<UPhysicalMaterial> WeaponPhysicalMaterial;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Component")
    TObjectPtr<USceneComponent> SceneRootComponent;

    /* 손잡이 메시 (원작 WeaponMeshComponent) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Component")
    TObjectPtr<USkeletalMeshComponent> HandleMeshComponent;

    /* 날 메시 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Component")
    TObjectPtr<USkeletalMeshComponent> BladeMeshComponent;

    /* 손잡이 판정 캡슐 (원작 CapsuleComponent) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Component")
    TObjectPtr<UCapsuleComponent> HandleCollisionComponent;

    /* 날 판정 캡슐 (원작 CapsuleComponent2) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Weapon|Component")
    TObjectPtr<UCapsuleComponent> BladeCollisionComponent;
};
