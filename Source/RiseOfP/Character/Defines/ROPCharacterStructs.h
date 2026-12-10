// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <UObject/PrimaryAssetId.h>
#include "ROPCharacterStructs.generated.h"

class UAnimMontage;

/**
 * 이동 몽타주 복제 정보
 */
USTRUCT()
struct FROPMoveMontageRepInfo
{
    GENERATED_BODY()

public:
    /* 재생 중인 이동 몽타주 (nullptr = 이동 몽타주 없음) */
    UPROPERTY()
    TObjectPtr<UAnimMontage> Montage = nullptr;

    UPROPERTY()
    float PlayRate = 1.f;

    /* 멈출 때 블렌드 아웃 시간 (음수 = 몽타주 설정) */
    UPROPERTY()
    float StopBlendOutTime = -1.f;

    /* 오프닝 몽타주 섹션 이름 */
    UPROPERTY()
    FName OpeningSection;

public:
    void Reset();
};

/**
 * 몬스터 처음 장비 (장비 종류 태그 → 아이템)
 * 몬스터는 인벤토리가 없으므로 서버 BeginPlay에서 장비 컴포넌트에 바로 넣는다.
 */
USTRUCT(BlueprintType)
struct FROPMonsterInitialEquipment
{
    GENERATED_BODY()

public:
    /* 장비 종류. 주무기 = Item.EquipmentSlots.Weapons (액션 그룹이 바뀜), 보조 손 무기 = Item.EquipmentSlots.WeaponSub */
    UPROPERTY(EditAnywhere, Category = "Equipment", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag SlotTag;

    /* 장착할 아이템 (ROPItemData) */
    UPROPERTY(EditAnywhere, Category = "Equipment", meta = (AllowedTypes = "ROPItem"))
    FPrimaryAssetId ItemId;
};