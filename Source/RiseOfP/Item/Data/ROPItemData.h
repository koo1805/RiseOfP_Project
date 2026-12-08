// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <concepts>
#include <Item/Defines/ROPItemStructs.h>
#include "Property/ROPItemProperty.h"
#include "ROPItemData.generated.h"

/**
 * 아이템 정적 데이터 (아이템 종류 하나당 에셋 하나)
 *
 * 게임 도중 바뀌지 않는 정보만 가진다. 수량, 장착 슬롯처럼 플레이 중 바뀌는 값은 아이템 인스턴스가 가진다.
 *  - BasicInfo  : 모든 아이템이 공통으로 가지는 정보 (이름, 설명, 아이콘, 종류, 최대 중첩 수량)
 *  - Properties : 아이템마다 다른 고유 속성 목록. FROPItemProperty를 상속한 구조체를 필요한 것만 추가한다.
 *                 같은 타입의 속성은 하나만 넣는다 (GetItemProperty는 처음 찾은 것을 반환).
 *
 * PrimaryDataAsset이므로 FPrimaryAssetId로 식별하고 AssetManager를 통해 로드한다.
 * 네트워크로는 에셋 포인터 대신 FPrimaryAssetId를 복제하고, 각 머신이 ID로 이 에셋을 찾아 쓴다.
 */
UCLASS()
class RISEOFP_API UROPItemData : public UPrimaryDataAsset
{
	GENERATED_BODY()
	
#pragma region[PrimaryDataAsset Function Override]
public:
    virtual FPrimaryAssetId GetPrimaryAssetId() const override;

#if WITH_EDITOR
private:
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
#pragma endregion

public:
    /* 아이템 Primary Asset Type (Project Settings > Asset Manager에 등록한 이름과 같아야 한다) */
    static FPrimaryAssetType GetItemAssetType()
    {
        return FPrimaryAssetType(TEXT("ROPItem"));
    }

    /* 에셋 이름으로 아이템 ID 생성 (예: DA_RoseSword) */
    static FPrimaryAssetId MakeItemId(const FName& ItemAssetName)
    {
        return FPrimaryAssetId(GetItemAssetType(), ItemAssetName);
    }

    /* 아이템 기본 정보 반환 */
    const FROPItemBasicInfo& GetBasicInfo() const
    {
        return BasicInfo;
    }

    /* 아이템 고유 속성 반환 */
    template<std::derived_from<FROPItemProperty> T>
    const T* GetItemProperty() const
    {
        for (const TInstancedStruct<FROPItemProperty>& Property : Properties)
        {
            if (const T* Found = Property.GetPtr<T>())
            {
                return Found;
            }
        }

        return nullptr;
    }

private:
    /* 아이템 기본 정보 */
    UPROPERTY(EditDefaultsOnly, Category = "Item")
    FROPItemBasicInfo BasicInfo;

    /* 아이템 고유 속성 */
    UPROPERTY(EditDefaultsOnly, Category = "Item", meta = (ExcludeBaseStruct))
    TArray<TInstancedStruct<FROPItemProperty>> Properties;
};
