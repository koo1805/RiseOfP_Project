// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayTagContainer.h>
#include "ROPCostumeComponent.generated.h"

class AROPCharacterBase;
class UMaterialInterface;
class UROPEquipmentActorComponent;
class UROPItemData;
class USkeletalMesh;
class USkeletalMeshComponent;
struct FROPItemProperty_Costume;
struct FStreamableHandle;

/* 의상이 바꾸는 메시 컴포넌트 하나와, 벗었을 때 돌아갈 기본 모습 */
USTRUCT()
struct FROPCostumePart
{
    GENERATED_BODY()

public:
    UPROPERTY(Transient)
    TObjectPtr<USkeletalMeshComponent> MeshComponent;

    /* 캐릭터 BP에 지정된 메시 (비어 있을 수 있다) */
    UPROPERTY(Transient)
    TObjectPtr<USkeletalMesh> DefaultMesh;

    /* 캐릭터 BP에서 바꿔 둔 머티리얼 (없으면 빈 배열) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UMaterialInterface>> DefaultMaterials;
};

/**
 * 장착한 의상(옷, 모자·가면, 안경)을 캐릭터 메시에 적용하는 컴포넌트
 *
 * 어떤 의상인지는 UROPEquipmentActorComponent가 모두에게 복제한다. 여기서는 각 머신이 그 값을 보고 모습만 맞춘다.
 *  - 옷 : 몸 메시를 교체한다 / 모자·안경 : 몸에 붙은 전용 메시 컴포넌트에 넣는다
 *  - 바뀔 때마다 세 부위를 모두 다시 계산하므로 장착 순서와 상관없이 결과가 같다
 *  - 메시 로드가 끝날 때까지 이전 모습을 유지한다
 *  - 데디케이티드 서버는 그리지 않으므로 메시를 로드하지도 바꾸지도 않는다 (옷이 모두 같은 PhysicsAsset을 써서 피격 도형도 같다)
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPCostumeComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPCostumeComponent();

#pragma region[Parent Functions Override]
protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
#pragma endregion

#pragma region[Member Functions]
private:
    /* 장비가 바뀌었을 때. 의상 슬롯만 처리한다 */
    void HandleEquipmentActorChanged(const FGameplayTag& SlotTag, const FPrimaryAssetId& ItemId, const UROPItemData* ItemData);

    /* 시작할 때 이미 입고 있던 의상의 정보가 준비됨 */
    void HandleInitialItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, FGameplayTag SlotTag);

    /* 필요한 메시를 로드한 뒤 모습을 맞춘다. 로드 중에 다시 불리면 이전 로드는 버린다 */
    void RefreshCostume();

    /* 지금 장착 상태대로 모든 부위의 메시와 숨김을 맞춘다 */
    void ApplyCostume();

    /* 그 부위에 장착한 의상 속성. 없으면 nullptr */
    const FROPItemProperty_Costume* FindCostume(const FGameplayTag& SlotTag) const;

    /* 로드된 의상 메시. 의상이 없거나 로드에 실패했으면 nullptr */
    USkeletalMesh* ResolveMesh(const FROPItemProperty_Costume* Costume) const;

    /* 부위의 메시를 바꾼다. NewMesh가 nullptr이면 기본 모습으로 되돌린다 */
    void SetPartMesh(const FROPCostumePart& Part, USkeletalMesh* NewMesh, bool bKeepAnimation) const;

    FROPCostumePart MakePart(USkeletalMeshComponent* Component) const;
    USkeletalMeshComponent* FindMeshComponent(const FName& ComponentName) const;
#pragma endregion

private:
    /* 캐릭터 BP의 메시 컴포넌트 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Costume")
    FName HairComponentName = TEXT("Hair");

    UPROPERTY(EditDefaultsOnly, Category = "Costume")
    FName HeadComponentName = TEXT("Headgear");

    UPROPERTY(EditDefaultsOnly, Category = "Costume")
    FName EyewearComponentName = TEXT("Glasses");

private:
    UPROPERTY(Transient)
    FROPCostumePart BodyPart;

    UPROPERTY(Transient)
    FROPCostumePart HeadPart;

    UPROPERTY(Transient)
    FROPCostumePart EyewearPart;

    UPROPERTY(Transient)
    TObjectPtr<USkeletalMeshComponent> HairComponent;

    /* 슬롯 묶음(Costume.Body / Head / Eyewear)별로 장착한 의상 */
    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<const UROPItemData>> EquippedCostumes;

    TWeakObjectPtr<UROPEquipmentActorComponent> EquipmentActorComponent;

    TSharedPtr<FStreamableHandle> MeshLoadHandle;
};