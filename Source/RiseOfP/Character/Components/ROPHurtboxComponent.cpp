// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/Components/ROPHurtboxComponent.h"
#include <GlobalDefines/ROPLogDefines.h>
#include <Data/HitZone/ROPHitZoneData.h>

#include <GameFramework/Character.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/CapsuleComponent.h>
#include <PhysicsEngine/PhysicsAsset.h>
#include <PhysicsEngine/SkeletalBodySetup.h>
#include <PhysicsEngine/AggregateGeom.h>
#include <Engine/SkinnedAsset.h>
#include <DrawDebugHelpers.h>

namespace
{
    // ROP.Debug.Hurtbox 값이 바뀌면 게임 중인 모든 Hurtbox의 디버그 Tick을 다시 정함
    void OnHurtboxDebugChanged(IConsoleVariable* Var)
    {
        for (TObjectIterator<UROPHurtboxComponent> It; It; ++It)
        {
            UROPHurtboxComponent* Hurtbox = *It;
            if (IsValid(Hurtbox) && Hurtbox->HasBegunPlay())
            {
                Hurtbox->UpdateDebugDrawTick();
            }
        }
    }
}

// Hurtbox 디버그 : 1 = 서버 기준 | 2 = 클라이언트 기준 | 3 = 둘 다
static TAutoConsoleVariable<int32> CVarROPHurtboxDebug(
    TEXT("ROP.Debug.Hurtbox"),
    0,
    TEXT("Hurtbox 그리기 (판정 기준) : 1 = 서버 월드(주황), 2 = 클라이언트 월드(청록), 3 = 둘 다 .. Standalone / Listen 호스트는 서버 월드. 서버 월드 그림은 PIE 단일 프로세스에서만 보임"),
    FConsoleVariableDelegate::CreateStatic(&OnHurtboxDebugChanged),
    ECVF_Default
);

// Sets default values for this component's properties
UROPHurtboxComponent::UROPHurtboxComponent()
{
    // 평소에는 Tick을 활성화 하지 않음 -> ROP.Debug.Hurtbox로 켤 때만 Tick을 활성화 함
	PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bStartWithTickEnabled = false;

    // 그 프레임의 애니메이션 Bone 갱신이 끝난 뒤에 그림
    PrimaryComponentTick.TickGroup = TG_PostUpdateWork;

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

    // CVar가 이미 켜진 상태에서 생성된 캐릭터도 바로 그리도록함
    UpdateDebugDrawTick();
}

void UROPHurtboxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

#if ENABLE_DRAW_DEBUG
    if (false == ShouldDrawDebug())
    {
        SetComponentTickEnabled(false);
        return;
    }

    // 판정기준 -> 서버 월드 = 주황, 클라이언트 = 청록
    DrawDebugHurtbox(0.0f, (GetNetMode() != NM_Client) ? FColor::Orange : FColor::Cyan);
#endif
}
#pragma endregion

#pragma region[Member Functions]
void UROPHurtboxComponent::EnsureServerBoneRefresh()
{
    // 판정은 권한이 있는 쪽에서 처리함
    if (false == bUseSafeBoneRefreshOnServer || GetNetMode() == NM_Client)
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
        ROP_SUBLOG(LogROPCharacter, Warning, TEXT("[%s] Hurtbox : owner did not enable server bone refresh (bServerBoneRefresh). VisibilityBasedAnimTickOption %s -> AlwaysTickPoseAndRefreshBones"),
            *GetNameSafe(GetOwner()), *UEnum::GetValueAsString(MeshComp->VisibilityBasedAnimTickOption));

        MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    }

    // URO가 켜져있으면 화면에 안보이는 메쉬의 본 갱신이 몇 프레임씩 건너뛰어짐
    if (MeshComp->bEnableUpdateRateOptimizations)
    {
        ROP_SUBLOG(LogROPCharacter, Warning, TEXT("[%s] Hurtbox : owner did not enable server bone refresh (bServerBoneRefresh). Disabling update rate optimizations"),
            *GetNameSafe(GetOwner()));

        MeshComp->bEnableUpdateRateOptimizations = false;
    }
}

bool UROPHurtboxComponent::ShouldDrawDebug() const
{
    const int32 DebugLevel = CVarROPHurtboxDebug.GetValueOnGameThread();
    const bool bServerWorld = (GetNetMode() != NM_Client);

    // 1 = 서버 월드, 2 = 클라이언트 월드, 3 = 둘 다(비트 플래그)
    return bServerWorld ? (0 != (DebugLevel & 1)) : (0 != (DebugLevel & 2));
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
    OutShapes.Reset();

    if (false == bHurtboxEnabled)
    {
        return false;
    }

    RebuildCache();

    // 캐릭터 캡슐
    if (CacheReport.Source == EROPHurtboxSource::CharacterCapsule)
    {
        const UCapsuleComponent* Capsule = GetOwnerCapsule();
        if (nullptr == Capsule)
        {
            return false;
        }

        const float Radius = Capsule->GetScaledCapsuleRadius();
        const float SegmentHalf = FMath::Max(0.0f, Capsule->GetScaledCapsuleHalfHeight() - Radius);
        const FVector Center = Capsule->GetComponentLocation();
        const FVector Up = Capsule->GetUpVector();

        FROPHurtboxWorldShape& WorldShape = OutShapes.AddDefaulted_GetRef();
        WorldShape.BoneName = NAME_None;
        WorldShape.Type = EROPHurtboxShapeType::Capsule;
        WorldShape.PointA = Center - Up * SegmentHalf;
        WorldShape.PointB = Center + Up * SegmentHalf;
        WorldShape.Radius = Radius;
        return true;
    }

    const USkeletalMeshComponent* MeshComp = GetTargetMesh();
    if (nullptr == MeshComp || CachedShapes.IsEmpty())
    {
        return false;
    }

    OutShapes.Reserve(CachedShapes.Num());
    for (const FROPHurtboxShape& Shape : CachedShapes)
    {
        // 현재 애니메이션 Bone 위치
        const FTransform BoneWorldTransform = MeshComp->GetBoneTransform(Shape.BoneIndex);
        OutShapes.Add(MakeWorldShape(Shape, BoneWorldTransform));
    }

    return OutShapes.Num() > 0;
}

bool UROPHurtboxComponent::RebuildCache()
{
    const USkeletalMeshComponent* MeshComp = GetTargetMesh();
    const USkinnedAsset* CurrentSkinnedAsset = MeshComp ? MeshComp->GetSkinnedAsset() : nullptr;

    EROPHurtboxSource CurrentSource = EROPHurtboxSource::None;
    const UPhysicsAsset* CurrentPhysicsAsset = ResolvePhysicsAsset(CurrentSource);

    const bool bChanged = !bUsedChache
        || CachedSkinnedAsset.Get() != CurrentSkinnedAsset
        || CachedPhysicsAsset.Get() != CurrentPhysicsAsset
        || CacheReport.Source != CurrentSource;

    if (false == bChanged)
    {
        return false;
    }

    ForceRebuildCache();

    return true;
}

void UROPHurtboxComponent::ForceRebuildCache()
{
    // 강제 캐싱 전 초기화
    CachedShapes.Reset();
    CacheReport = FROPHurtboxCacheReport();

    USkeletalMeshComponent* MeshComp = GetTargetMesh();
    CachedSkinnedAsset = MeshComp ? MeshComp->GetSkinnedAsset() : nullptr;

    EROPHurtboxSource Source = EROPHurtboxSource::None;
    UPhysicsAsset* PhysicsAsset = ResolvePhysicsAsset(Source);

    CachedPhysicsAsset = PhysicsAsset;
    CacheReport.Source = Source;
    CacheReport.PhysicsAsset = PhysicsAsset;
    bUsedChache = true;

    switch (Source)
    {
    case EROPHurtboxSource::HitPhysicsAsset:
    case EROPHurtboxSource::MeshPhysicsAsset:
        CacheShapesFromPhysicsAsset(PhysicsAsset, MeshComp);
        break;

    // 캡슐은 컴포넌트에서 바로 읽으므로 캐시할 도형이 없음 -> GetWorldShapes에서 처리
    case EROPHurtboxSource::CharacterCapsule:
        ROP_SUBLOG(LogROPCharacter, Warning, TEXT("[%s] No Physics Asset for Hurtbox!! Using character capsule"), *GetNameSafe(GetOwner()));
        break;

    default:
        ROP_SUBLOG(LogROPCharacter, Warning, TEXT("[%s] No Physics Asset and Character Capsule!! Hurtbox disabled..."), *GetNameSafe(GetOwner()));
        break;
    }

    if (Source == EROPHurtboxSource::MeshPhysicsAsset)
    {
        ROP_SUBLOG(LogROPCharacter, Log, TEXT("[%s] HitPhysicsAsset is Not set. Using Mesh Physics Asset: [ %s ]"), *GetNameSafe(GetOwner()), *GetNameSafe(PhysicsAsset));
    }

    if (CacheReport.NumTinyShapes > 0)
    {
        ROP_SUBLOG(LogROPCharacter, Log, TEXT("[%s] Hurtbox <<%s>> Tiny Shapes : %d Ignored (Radius < %.1f cm)"), 
            *GetNameSafe(GetOwner()), *GetNameSafe(PhysicsAsset), CacheReport.NumTinyShapes, MinShapeRadius);
    }

    if (CacheReport.NumMissingBoneBodies > 0 || CacheReport.NumNoSupportedShapes > 0)
    {
        ROP_SUBLOG(LogROPCharacter, Warning, TEXT("[%s] Hurtbox <<%s>> shapes: %d | Missing Bone: %d | NotSupportShape: %d | Ignored Bone: %d"),
            *GetNameSafe(GetOwner()), *GetNameSafe(PhysicsAsset), 
            CacheReport.NumShapes, CacheReport.NumMissingBoneBodies, CacheReport.NumNoSupportedShapes, CacheReport.NumIgnoredBodies);
    }
}

const FROPHitZone& UROPHurtboxComponent::ResolveHitZone(const FName& BoneName, int32* OutHitZoneIndex) const
{
    // 데이터가 없을 때 반환할 기본 부위
    static const FROPHitZone EmptyHitZone;

    if (nullptr == HitZoneData)
    {
        if (OutHitZoneIndex)
        {
            *OutHitZoneIndex = INDEX_NONE;
        }

        return EmptyHitZone;
    }
    
    // 판정에 사용할 메시와 같은 Mesh로 부모 Bone을 따라감
    return HitZoneData->ResolveHitZone(BoneName, GetTargetMesh(), OutHitZoneIndex);
}

void UROPHurtboxComponent::DrawDebugHurtbox(float Duration, FColor Color)
{
#if ENABLE_DRAW_DEBUG

    const UWorld* World = GetWorld();
    if(nullptr == World)
    {
        return;
    }

    TArray<FROPHurtboxWorldShape> Shapes;
    if (false == GetWorldShapes(Shapes))
    {
        return;
    }
    
    for (const FROPHurtboxWorldShape& Shape : Shapes)
    {
        switch (Shape.Type)
        {
        case EROPHurtboxShapeType::Sphere:
            DrawDebugSphere(World, Shape.PointA, Shape.Radius, 12, Color, false, Duration);
            break;

        case EROPHurtboxShapeType::Capsule:
        {
            const FVector Axis = Shape.PointB - Shape.PointA;
            const FVector Center = (Shape.PointA + Shape.PointB) * 0.5f;
            const float HalfHeight = Axis.Size() * 0.5f + Shape.Radius;
            const FQuat Rotation = Axis.IsNearlyZero() ? FQuat::Identity : FRotationMatrix::MakeFromZ(Axis).ToQuat();

            DrawDebugCapsule(World, Center, HalfHeight, Shape.Radius, Rotation, Color, false, Duration);
            break;
        }

        case EROPHurtboxShapeType::Box:
            DrawDebugBox(World, Shape.BoxTransform.GetLocation(), Shape.BoxHalfExtent, Shape.BoxTransform.GetRotation(), Color, false, Duration);
            break;
        }
    }

#endif
}

void UROPHurtboxComponent::UpdateDebugDrawTick()
{
#if ENABLE_DRAW_DEBUG
        SetComponentTickEnabled(ShouldDrawDebug());
#endif
}

UPhysicsAsset* UROPHurtboxComponent::ResolvePhysicsAsset(EROPHurtboxSource& OutSource) const
{
    // 1. 판정 전용 PhysicsAsset
    if (HitPhysicsAsset)
    {
        OutSource = EROPHurtboxSource::HitPhysicsAsset;
        return HitPhysicsAsset;
    }

    // 2. Mesh 기존의 PhysicsAsset
    if (const USkeletalMeshComponent* MeshComp = GetTargetMesh())
    {
        if (UPhysicsAsset* MeshPhysicsAsset = MeshComp->GetPhysicsAsset())
        {
            OutSource = EROPHurtboxSource::MeshPhysicsAsset;
            return MeshPhysicsAsset;
        }
    }

    // 3. Character Capsule 또는 판정 없음
    OutSource = (bUseCharacterCapsule && GetOwnerCapsule()) ? EROPHurtboxSource::CharacterCapsule : EROPHurtboxSource::None;

    return nullptr;
}

void UROPHurtboxComponent::CacheShapesFromPhysicsAsset(UPhysicsAsset* PhysicsAsset, const USkeletalMeshComponent* MeshComp)
{
    // 예외 처리
    if (nullptr == PhysicsAsset || nullptr == MeshComp)
    {
        return;
    }

    for (const USkeletalBodySetup* BodySetup : PhysicsAsset->SkeletalBodySetups)
    {
        if (nullptr == BodySetup)
        {
            continue;
        }

        const FName BoneName = BodySetup->BoneName;

        // 무시해야할 Bone
        if (IgnoredBones.Contains(BoneName))
        {
            ++CacheReport.NumIgnoredBodies;
            continue;
        }

        // PhysicsAsset과 Mesh는 Bone 이름으로만 연결됨 -> Mesh에 없는 Bone의 Body는 무시
        const int32 BoneIndex = MeshComp->GetBoneIndex(BoneName);
        if (BoneIndex == INDEX_NONE)
        {
            ++CacheReport.NumMissingBoneBodies;
            continue;
        }

        const FKAggregateGeom& AggGeom = BodySetup->AggGeom;
        int32 NumSupported = 0;

        // Sphere
        for (const FKSphereElem& Elem : AggGeom.SphereElems)
        {
            // 너무 작은 도형은 뺌
            if (Elem.Radius < MinShapeRadius)
            {
                ++CacheReport.NumTinyShapes;
                ++NumSupported;
                continue;
            }

            FROPHurtboxShape& Shape = CachedShapes.AddDefaulted_GetRef();
            Shape.BoneName = BoneName;
            Shape.BoneIndex = BoneIndex;
            Shape.Type = EROPHurtboxShapeType::Sphere;
            Shape.LocalTransform = Elem.GetTransform();
            Shape.Radius = Elem.Radius;
            ++NumSupported;
        }

        // Capsule [Sphyl] -> 길이는 두 Sphere사이의 거리
        for (const FKSphylElem& Elem : AggGeom.SphylElems)
        {
            // 너무 작은 도형은 뺌
            if (Elem.Radius < MinShapeRadius)
            {
                ++CacheReport.NumTinyShapes;
                ++NumSupported;
                continue;
            }

            FROPHurtboxShape& Shape = CachedShapes.AddDefaulted_GetRef();
            Shape.BoneName = BoneName;
            Shape.BoneIndex = BoneIndex;
            Shape.Type = EROPHurtboxShapeType::Capsule;
            Shape.LocalTransform = Elem.GetTransform();
            Shape.Radius = Elem.Radius;
            Shape.HalfLength = Elem.Length * 0.5f;
            ++NumSupported;
        }

        // Box
        if (bAllowBoxShape)
        {
            for (const FKBoxElem& Elem : AggGeom.BoxElems)
            {
                FROPHurtboxShape& Shape = CachedShapes.AddDefaulted_GetRef();
                Shape.BoneName = BoneName;
                Shape.BoneIndex = BoneIndex;
                Shape.Type = EROPHurtboxShapeType::Box;
                Shape.LocalTransform = Elem.GetTransform();
                Shape.BoxHalfExtent = FVector(Elem.X, Elem.Y, Elem.Z) * 0.5f;
                ++NumSupported;
            }
        }

        // 나머지 도형들은 무시
        CacheReport.NumNoSupportedShapes += AggGeom.GetElementCount() - NumSupported;
    }

    CacheReport.NumShapes = CachedShapes.Num();
}

FROPHurtboxWorldShape UROPHurtboxComponent::MakeWorldShape(const FROPHurtboxShape& Shape, const FTransform& BoneWorldTransform)
{
    // Bone Transform에는 컴포넌트 스케일이 포함되어있음
    const FTransform ElemWorld = Shape.LocalTransform * BoneWorldTransform;
    const FVector Scale = ElemWorld.GetScale3D().GetAbs();

    FROPHurtboxWorldShape WorldShape;
    WorldShape.BoneName = Shape.BoneName;
    WorldShape.Type = Shape.Type;

    switch (Shape.Type)
    {
    case EROPHurtboxShapeType::Sphere:
        WorldShape.PointA = ElemWorld.GetLocation();
        WorldShape.PointB = WorldShape.PointA;
        WorldShape.Radius = Shape.Radius * Scale.GetMax();
        break;

    case EROPHurtboxShapeType::Capsule:
        WorldShape.PointA = ElemWorld.TransformPosition(FVector(0.0f, 0.0f, -Shape.HalfLength));
        WorldShape.PointB = ElemWorld.TransformPosition(FVector(0.0f, 0.0f, Shape.HalfLength));
        WorldShape.Radius = Shape.Radius * FMath::Max(Scale.X, Scale.Y);
        break;

    case EROPHurtboxShapeType::Box:
        WorldShape.BoxTransform = ElemWorld;
        WorldShape.BoxTransform.RemoveScaling();
        WorldShape.BoxHalfExtent = Shape.BoxHalfExtent * Scale;
        WorldShape.PointA = WorldShape.BoxTransform.GetLocation();
        WorldShape.PointB = WorldShape.PointA;
        break;
    }

    return WorldShape;
}
#pragma endregion