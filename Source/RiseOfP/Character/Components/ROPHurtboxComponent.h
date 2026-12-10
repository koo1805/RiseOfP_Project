// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ROPHurtboxComponent.generated.h"

// 전방 선언
class UPhysicsAsset;
class USkinnedAsset;
class USkeletalMeshComponent;
class UCapsuleComponent;
class UROPHitZoneData;

struct FROPHitZone;

// Hurtbox 도형 종류
UENUM(BlueprintType)
enum class EROPHurtboxShapeType : uint8
{
    Sphere,
    Capsule,
    Box,
};

// Hurtbox 데이터를 어디서 참조했는지
UENUM(BlueprintType)
enum class EROPHurtboxSource : uint8
{
    // 판정 없음
    None,
    // 판정 전용 PhysicsAsset
    HitPhysicsAsset,
    // Mesh에 달린 기존 PhysicsAsset
    MeshPhysicsAsset,
    // 캐릭터의 캡슐
    CharacterCapsule,
};

// PhysicsAsset의 도형들을 캐시(저장)할 구조체
// 위치는 Bone기준 로컬 값 / 월드 위치는 판정 시점에 Bone Transform을 곱해서 구함
USTRUCT()
struct FROPHurtboxShape
{
    GENERATED_BODY()

    // 이 도형이 붙은 Bone 이름 (히트존 조회 키)
    UPROPERTY()
    FName BoneName;

    // Mesh에서의 Bone 인덱스 -> Mesh가 바뀌면 다시 구해야함
    UPROPERTY()
    int32 BoneIndex = INDEX_NONE;

    // 이 도형의 모양
    UPROPERTY()
    EROPHurtboxShapeType Type = EROPHurtboxShapeType::Sphere;

    // Bone 기준 도형 Transform
    UPROPERTY()
    FTransform LocalTransform;

    // Sphere / Capsule 반지름
    UPROPERTY()
    float Radius = 0.0f;

    // Capsule 길이의 절반
    UPROPERTY()
    float HalfLength = 0.0f;

    // Box 크기의 절반
    UPROPERTY()
    FVector BoxHalfExtent = FVector::ZeroVector;
};

// 월드 공간기준의 Hurtbox 도형
// 판정과 서버 리와인드에 사용할 것
USTRUCT(BlueprintType)
struct FROPHurtboxWorldShape
{
    GENERATED_BODY()

    // 이 도형이 붙은 Bone 이름 (히트존 조회 키)
    UPROPERTY(BlueprintReadOnly)
    FName BoneName;

    // 이 도형의 모양
    UPROPERTY(BlueprintReadOnly)
    EROPHurtboxShapeType Type = EROPHurtboxShapeType::Sphere;

    // Sphere = 같은 점 / Capsule = 선분 양 끝
    UPROPERTY(BlueprintReadOnly)
    FVector PointA = FVector::ZeroVector;
    
    UPROPERTY(BlueprintReadOnly)
    FVector PointB = FVector::ZeroVector;

    // Sphere / Capsule 반지름
    UPROPERTY(BlueprintReadOnly)
    float Radius = 0.0f;

    // Box : 월드 Transform
    UPROPERTY(BlueprintReadOnly)
    FTransform BoxTransform;

    // Box 크기의 절반
    UPROPERTY(BlueprintReadOnly)
    FVector BoxHalfExtent = FVector::ZeroVector;
};

// [디버그] 캐시 결과 요약
USTRUCT(BlueprintType)
struct FROPHurtboxCacheReport
{
    GENERATED_BODY()

    // Hurtbox 참조 정보
    UPROPERTY(BlueprintReadOnly)
    EROPHurtboxSource Source = EROPHurtboxSource::None;

    // 실제로 데이터를 가져온 PhysicsAsset
    UPROPERTY(BlueprintReadOnly)
    TObjectPtr<UPhysicsAsset> PhysicsAsset;

    // 캐시한 도형의 수
    UPROPERTY(BlueprintReadOnly)
    int32 NumShapes = 0;

    // IgnoredBones로 제외한 바디 수
    UPROPERTY(BlueprintReadOnly)
    int32 NumIgnoredBodies = 0;

    // Mesh에 Bone이 없어서 무시한 바디 수 -> 판정할 PhysicsAsset의 스켈레톤과 불일치
    UPROPERTY(BlueprintReadOnly)
    int32 NumMissingBoneBodies = 0;

    // 지원하지 않는 도형이라 무시한 요소 수
    UPROPERTY(BlueprintReadOnly)
    int32 NumNoSupportedShapes = 0;

    // 반지름이 지정된 값보다 작아서 무시한 도형 수
    UPROPERTY(BlueprintReadOnly)
    int32 NumTinyShapes = 0;
};

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class RISEOFP_API UROPHurtboxComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UROPHurtboxComponent();

#pragma region[Parent Functions Override]
protected:
	// Called when the game starts
	virtual void BeginPlay() override;
#pragma endregion

#pragma region[Member Functions]
public:
    // 현재 PhysicsAsset의 도형을 구하는 함수 -> 예전 캐시라면 다시 캐싱함
    // 판정이 꺼져있거나 도형이 없으면 false 반환
    bool GetWorldShapes(TArray<FROPHurtboxWorldShape>& OutShapes);

    // 캐시 재생성 -> 캐시가 지금 Mesh/PhysicsAsset과 맞는지 비교하고 다르면 재생성
    bool RebuildCache();

    // 캐시를 무조건 다시 생성
    void ForceRebuildCache();

    // 판정 기준 Mesh 가져오기
    USkeletalMeshComponent* GetTargetMesh() const;

    // 판정 On / Off -> 사망시 끔
    UFUNCTION(BlueprintCallable, Category = "Hurtbox")
    void SetHurtboxEnabled(bool bEnable) { bHurtboxEnabled = bEnable; }

    // 판정이 켜져있는지 여부
    UFUNCTION(BlueprintPure, Category = "Hurtbox")
    bool IsHurtboxEnabled() const { return bHurtboxEnabled; }

    // 판정 전용 PhysicsAsset 교체
    UFUNCTION(BlueprintCallable, Category = "Hurtbox")
    void SetHitPhysicsAsset(UPhysicsAsset* InPhysicsAsset);

    // 마지막 캐시 결과
    UFUNCTION(BlueprintPure, Category = "Hurtbox")
    const FROPHurtboxCacheReport& GetCacheReport() const { return CacheReport; }

    // 캐시한 도형 가져오기
    const TArray<FROPHurtboxShape>& GetCachedShapes() const { return CachedShapes; }

    // 히트존 데이터 가져오기
    UROPHitZoneData* GetHitZoneData() const { return HitZoneData; }

    // 판정할 Bone 찾기
    const FROPHitZone& ResolveHitZone(const FName& BoneName, int32* OutHitZoneIndex = nullptr) const;

    // [디버그 시각화]
    UFUNCTION(BlueprintCallable, Category = "Hurtbox|Debug")
    void DrawDebugHurtbox(float Duration = 0.f, FColor Color = FColor::Green);

private:
    // 해당 컴포넌트에서 화면과 관계없이 Bone을 갱신하도록 설정하는 함수
    void EnsureServerBoneRefresh();

    // 판정에 사용할 PhysicsAsset을 고르는 함수
    UPhysicsAsset* ResolvePhysicsAsset(EROPHurtboxSource& OutSource) const;

    // PhysicsAsset의 바디들을 읽어 도형들을 캐시하는 함수
    void CacheShapesFromPhysicsAsset(UPhysicsAsset* PhysicsAsset, const USkeletalMeshComponent* MeshComp);

    // 소유 캐릭터의 캡슐을 가져오는 함수 (없으면 nullptr)
    UCapsuleComponent* GetOwnerCapsule() const;

    // 로컬 도형 + 본 월드 트랜스폼 -> 월드 도형
    static FROPHurtboxWorldShape MakeWorldShape(const FROPHurtboxShape& Shape, const FTransform& BoneWorldTransform);
#pragma endregion

#pragma region[Settings]
private:
    // 판정 전용 PhysicsAsset -> Mesh에 붙이는게 아닌 데이터로만 가져오는 용도
    UPROPERTY(EditAnywhere, Category = "Hurtbox")
    TObjectPtr<UPhysicsAsset> HitPhysicsAsset;

    // 판정 부위별 속성 데이터 -> 비어있으면 기본값(배율: 1)
    UPROPERTY(EditAnywhere, Category = "Hurtbox")
    TObjectPtr<UROPHitZoneData> HitZoneData;

    // 판정에서 뺄 Bone -> [장신구, 머리카락, 옷 등]
    UPROPERTY(EditAnywhere, Category = "Hurtbox")
    TArray<FName> IgnoredBones;

    // 해당 수치보다 작은 반지름의 도형을 판정에서 빼기 위한 변수
    UPROPERTY(EditAnywhere, Category = "Hurtbox", meta = (ClampMin = "0.0", Units = "cm"))
    float MinShapeRadius = 2.0f;

    // Box 도형 허용 여부 플래그 -> false 일 때 box무시
    UPROPERTY(EditAnywhere, Category = "Hurtbox")
    uint8 bAllowBoxShape : 1 = false;

    // PhysicsAsset이 없을 때 캐릭터 Capsule로 대체할 지 -> false면 최종 판정 없음
    UPROPERTY(EditAnywhere, Category = "Hurtbox")
    uint8 bUseCharacterCapsule : 1 = false;

    // Mesh를 AlwaysTickPoseAndRefreshBones로 바꾸고 URO를 끔
    // 다른 곳에서 직접 관리할 때 false로 설정을 해당 컴포넌트에서 관리를 안하게 함
    UPROPERTY(EditAnywhere, Category = "Hurtbox")
    uint8 bForceBoneRefreshOnServer : 1 = true;
#pragma endregion

private:
    // 캐시한 도형
    UPROPERTY(Transient)
    TArray<FROPHurtboxShape> CachedShapes;

    // 마지막 캐시 결과
    UPROPERTY(Transient)
    FROPHurtboxCacheReport CacheReport;

    // 판정 켜짐 여부 플래그
    uint8 bHurtboxEnabled : 1 = true;

    // 캐시를 한번이라도 만들었는지 여부 플래그
    uint8 bUsedChache : 1 = false;

    // 캐시를 만들 때 사용한 Mesh 애셋과 PhysicsAsset (바뀌었는지 비교용)
    TWeakObjectPtr<const USkinnedAsset> CachedSkinnedAsset;
    TWeakObjectPtr<const UPhysicsAsset> CachedPhysicsAsset;
};
