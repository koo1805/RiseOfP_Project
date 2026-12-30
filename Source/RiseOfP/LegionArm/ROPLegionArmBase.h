// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include "ROPLegionArmBase.generated.h"

class USkeletalMeshComponent;

/**
 * 리전암 액터 베이스 클래스 (왼팔에 장착하는 의수)
 *
 * 무기처럼 장비 컴포넌트가 스폰하지만 붙는 방식이 다르다.
 *  - 무기   : 손 소켓에 매달린 물건
 *  - 리전암 : 피노와 같은 스켈레톤을 쓰는 몸의 일부. 몸 메시에 소켓 없이 붙어(아이템 AttachSocketName 비움) 몸 자세를 그대로 따라간다.
 * 자세는 팔 메시의 애님 BP(Copy Pose From Mesh, 붙은 부모 메시 사용)가 복사한다.
 * 리더 포즈를 쓰지 않는 이유 : 리더 포즈면 팔의 애님 BP가 돌지 않아 팔에만 있는 부품(퍼펫 스트링의 감긴 줄 등)을 따로 다룰 수 없다.
 *
 * 이 액터는 모습만 맡는다. 동작과 수치는 아이템의 LegionArm 속성, 언제 쓰는지는 어빌리티가 정한다.
 * 팔마다 다른 장치(줄, 방패 등)는 자식 클래스에 둔다.
 */
UCLASS(Abstract)
class RISEOFP_API AROPLegionArmBase : public AActor
{
    GENERATED_BODY()

public:
    AROPLegionArmBase();

#pragma region[Member Functions]
public:
    USkeletalMeshComponent* GetArmMeshComponent() const { return ArmMeshComponent; }
#pragma endregion

#pragma region[Components]
protected:
    /* 팔 메시 (루트). 몸 메시의 원점에 그대로 겹쳐 놓인다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "LegionArm|Component")
    TObjectPtr<USkeletalMeshComponent> ArmMeshComponent;
#pragma endregion
};
