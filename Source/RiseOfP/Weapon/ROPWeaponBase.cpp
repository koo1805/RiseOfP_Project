// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWeaponBase.h"
#include <Components/SceneComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/CapsuleComponent.h>
#include <Sound/SoundBase.h>
#include <PhysicalMaterials/PhysicalMaterial.h>

AROPWeaponBase::AROPWeaponBase()
{
    SceneRootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("RootComponent"));
    SetRootComponent(SceneRootComponent);

    /* 원작 컴포넌트 이름 유지 */
    HandleMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMeshComponent"));
    HandleMeshComponent->SetupAttachment(SceneRootComponent);

    BladeMeshComponent = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("BladeMeshComponent"));
    BladeMeshComponent->SetupAttachment(HandleMeshComponent);

    HandleCollisionComponent = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComponent"));
    HandleCollisionComponent->SetupAttachment(HandleMeshComponent);

    BladeCollisionComponent = CreateDefaultSubobject<UCapsuleComponent>(TEXT("CapsuleComponent2"));
    BladeCollisionComponent->SetupAttachment(BladeMeshComponent);

    /* 무기는 캐릭터 이동을 막지 않는다. 판정은 아직 구현 전이라 캡슐도 꺼 둔다 */
    const TArray<UPrimitiveComponent*> Primitives = {HandleMeshComponent, BladeMeshComponent, HandleCollisionComponent, BladeCollisionComponent };
    for (UPrimitiveComponent* Primitive : Primitives)
    {
        Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Primitive->SetGenerateOverlapEvents(false);
        Primitive->SetCanEverAffectNavigation(false);
    }

    PrimaryActorTick.bCanEverTick = false;

    /* 무기는 서버가 스폰해 복제한다. 소유 캐릭터가 보이는 클라이언트에게만 함께 보낸다 */
    bReplicates = true;
    bNetUseOwnerRelevancy = true;
}

#pragma region[Parent Functions Override]
void AROPWeaponBase::OnConstruction(const FTransform& Transform)
{
    Super::OnConstruction(Transform);

    SnapMeshAttachment();
}

void AROPWeaponBase::BeginPlay()
{
    Super::BeginPlay();

    StartHandleDecorationPhysics();
}
#pragma endregion

#pragma region[Member Functions]
void AROPWeaponBase::StartHandleDecorationPhysics()
{
    if (HandleDecorationPhysicsBoneName.IsNone())
    {
        return;
    }

    /* 보이는 연출 전용 : 화면이 없는 데디케이티드 서버에서는 계산하지 않는다 */
    if (GetNetMode() == NM_DedicatedServer)
    {
        return;
    }

    if (!HandleMeshComponent->GetSkeletalMeshAsset() || !HandleMeshComponent->GetPhysicsAsset())
    {
        return;
    }

    if (HandleMeshComponent->GetBoneIndex(HandleDecorationPhysicsBoneName) == INDEX_NONE)
    {
        return;
    }

    /*
     * 바디를 만들려면 콜리전이 켜져 있어야 한다. 물리 전용으로 켜고 모든 채널을 무시해
     * 캐릭터 / 월드 / 트레이스와는 부딪히지 않게 한다 (바디끼리는 컨스트레인트로만 이어진다)
     */
    HandleMeshComponent->SetCollisionObjectType(ECC_PhysicsBody);
    HandleMeshComponent->SetCollisionResponseToAllChannels(ECR_Ignore);
    HandleMeshComponent->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);

    if (HandleMeshComponent->Bodies.Num() == 0)
    {
        HandleMeshComponent->RecreatePhysicsState();
    }

    HandleMeshComponent->SetAllBodiesBelowSimulatePhysics(HandleDecorationPhysicsBoneName, true, true);
}


void AROPWeaponBase::SnapMeshAttachment()
{
    if (!bSnapMeshAttachment)
    {
        return;
    }

    /* 손잡이: 쥐는 위치 소켓이 액터 원점에 오도록 놓는다 */
    if (HandleMeshComponent->GetSkeletalMeshAsset() && HandleMeshComponent->DoesSocketExist(HandleSocketName))
    {
        HandleMeshComponent->SetRelativeTransform(FTransform::Identity);
        const FTransform SocketInComponent = HandleMeshComponent->GetSocketTransform(HandleSocketName, RTS_Component);
        HandleMeshComponent->SetRelativeTransform(SocketInComponent.Inverse());
    }

    if (!BladeMeshComponent->GetSkeletalMeshAsset())
    {
        return;
    }

    if (bBladeFollowsHandlePose)
    {
        /* 같은 스켈레톤: 손잡이 포즈를 그대로 따라가므로 손잡이 원점에 붙인다 */
        BladeMeshComponent->AttachToComponent(HandleMeshComponent, FAttachmentTransformRules::KeepRelativeTransform);
        BladeMeshComponent->SetRelativeTransform(FTransform::Identity);
        BladeMeshComponent->SetLeaderPoseComponent(HandleMeshComponent);
        return;
    }

    /* 날: 손잡이의 날 부착 소켓에 붙이고, 날의 손잡이 쪽 소켓이 그 위치에 겹치도록 반대로 옮긴다 */
    BladeMeshComponent->SetLeaderPoseComponent(nullptr);
    const FName AttachSocket = HandleMeshComponent->DoesSocketExist(BladeAttachSocketName) ? BladeAttachSocketName : NAME_None;
    BladeMeshComponent->AttachToComponent(HandleMeshComponent, FAttachmentTransformRules::KeepRelativeTransform, AttachSocket);
    BladeMeshComponent->SetRelativeTransform(FTransform::Identity);

    if (BladeMeshComponent->DoesSocketExist(HandleAttachSocketName))
    {
        const FTransform SocketInComponent = BladeMeshComponent->GetSocketTransform(HandleAttachSocketName, RTS_Component);
        BladeMeshComponent->SetRelativeTransform(SocketInComponent.Inverse());
    }
}
#pragma endregion

#pragma region[Sound]
USoundBase* AROPWeaponBase::FindSwingSound(EROPSkillMotionType MotionType, EROPSwingSoundWeight Weight) const
{
    const FROPSwingSoundSet* Found = SwingSounds.Find(MotionType);
    return Found ? Found->GetSound(Weight) : nullptr;
}

EPhysicalSurface AROPWeaponBase::GetWeaponSurfaceType() const
{
    return WeaponPhysicalMaterial ? WeaponPhysicalMaterial->SurfaceType.GetValue() : SurfaceType_Default;
}

USceneComponent* AROPWeaponBase::GetSwingSoundAttachComponent(FName& OutSocketName) const
{
    OutSocketName = NAME_None;

    /* 소켓이 있는 메시 (날 먼저) */
    if (false == SwingSoundSocketName.IsNone())
    {
        for (USkeletalMeshComponent* MeshComponent : { BladeMeshComponent.Get(), HandleMeshComponent.Get() })
        {
            if (MeshComponent && MeshComponent->GetSkeletalMeshAsset() && MeshComponent->DoesSocketExist(SwingSoundSocketName))
            {
                OutSocketName = SwingSoundSocketName;
                return MeshComponent;
            }
        }
    }

    /* 소켓이 없으면 메시가 있는 날 / 손잡이 원점 */
    for (USkeletalMeshComponent* MeshComponent : { BladeMeshComponent.Get(), HandleMeshComponent.Get() })
    {
        if (MeshComponent && MeshComponent->GetSkeletalMeshAsset())
        {
            return MeshComponent;
        }
    }

    return SceneRootComponent;
}
#pragma endregion
