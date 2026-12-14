// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include "ROPWeaponBase.generated.h"

class USceneComponent;
class USkeletalMeshComponent;
class UCapsuleComponent;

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
#pragma endregion

#pragma region[Member Functions]
public:
    USkeletalMeshComponent* GetHandleMeshComponent() const { return HandleMeshComponent; }
    USkeletalMeshComponent* GetBladeMeshComponent() const { return BladeMeshComponent; }

    /* 판정 캡슐 (콜리전은 꺼져있고 모양 데이터만 받아 사용) */
    UCapsuleComponent* GetHandleCollisionComponent() const { return HandleCollisionComponent; }
    UCapsuleComponent* GetBladeCollisionComponent() const { return BladeCollisionComponent; }

protected:
    /* 손잡이 / 날 메시를 소켓 기준으로 조립 (OnConstruction에서 호출) */
    void SnapMeshAttachment();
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
