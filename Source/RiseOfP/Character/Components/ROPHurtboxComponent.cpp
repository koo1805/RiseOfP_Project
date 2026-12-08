// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/ROPHurtboxComponent.h"
#include <GlobalDefines/ROPLogDefines.h>

#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/CapsuleComponent.h>
#include <PhysicsEngine/PhysicsAsset.h>
#include <PhysicsEngine/SkeletalBodySetup.h>
#include <PhysicsEngine/AggregateGeom.h>
#include <Engine/SkinnedAsset.h>
#include <DrawDebugHelpers.h>

// Sets default values for this component's properties
UROPHurtboxComponent::UROPHurtboxComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
    SetIsReplicatedByDefault(false);
}

#pragma region[Parent Functions Override]
void UROPHurtboxComponent::BeginPlay()
{
	Super::BeginPlay();

    // 메쉬 설정
    EnsureServerBoneRefresh();

    // 캐시 강제 생성
    ForceRebuildCache();	
}
#pragma endregion

#pragma region[Member Functions]
void UROPHurtboxComponent::EnsureServerBoneRefresh()
{
    // 판정은 권한이 있는 쪽에서 처리함
    if (false == bForceBoneRefreshOnServer || GetNetMode() == NM_Client)
    {
        return;
    }

    USkeletalMeshComponent* MeshComp = GetTargetMesh();
    if (nullptr == MeshComp)
    {
        return;
    }

    if (MeshComp->VisibilityBasedAnimTickOption != EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)
    {
        ROP_SUBLOG(LogROPCharacter, Log, TEXT("[%s] Hurtbox : VisibilityBasedAnimTickOption %s -> AlwaysTickPoseAndRefreshBones"),
            *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(MeshComp->VisibilityBasedAnimTickOption));

        MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    }

    // URO가 켜져있으면 화면에 안보이는 메쉬의 본 갱신이 몇 프레임씩 건너뛰어짐
    if (MeshComp->bEnableUpdateRateOptimizations)
    {
        ROP_SUBLOG(LogROPCharacter, Log, TEXT("[%s] Hurtbox : disabling update rate optimizations"), *GetNameSafe(GetOwner()));

        MeshComp->bEnableUpdateRateOptimizations = false;
    }
}

USkeletalMeshComponent* UROPHurtboxComponent::GetTargetMesh() const
{
    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
    return OwnerCharacter ? OwnerCharacter->GetMesh() : nullptr;
}

UCapsuleComponent* UROPHurtboxComponent::GetOwnerCapsule() const
{
    const ACharacter* OwnerCharacter = Cast<ACharacter>(GetOwner());
    return OwnerCharacter ? OwnerCharacter->GetCapsuleComponent() : nullptr;
}

void UROPHurtboxComponent::SetHitPhysicsAsset(UPhysicsAsset* InPhysicsAsset)
{
    HitPhysicsAsset = InPhysicsAsset;

    // 다음 조회할 때 RebuildCache가 PhysicsAsset변경을 감지해 다시 캐싱함
}

bool UROPHurtboxComponent::GetWorldShapes(TArray<FROPHurtboxWorldShape>& OutShapes)
{
    
}

bool UROPHurtboxComponent::RebuildCache()
{
    return false;
}

void UROPHurtboxComponent::ForceRebuildCache()
{
}

void UROPHurtboxComponent::DrawDebugHurtbox(float Duration, FColor Color)
{
}

UPhysicsAsset* UROPHurtboxComponent::ResolvePhysicsAsset(EROPHurtboxSource& OutSource) const
{
    return nullptr;
}

void UROPHurtboxComponent::CacheShapesFromPhysicsAsset(UPhysicsAsset* PhysicsAsset, const USkeletalMeshComponent* MeshComp)
{
}

FROPHurtboxWorldShape UROPHurtboxComponent::MakeWorldShape(const FROPHurtboxShape& Shape, const FTransform& BoneWorldTransform)
{
    return FROPHurtboxWorldShape();
}
#pragma endregion