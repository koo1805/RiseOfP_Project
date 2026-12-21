// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <UObject/PrimaryAssetId.h>
#include "ROPCharacterStructs.generated.h"

class UAnimMontage;
class UMeshComponent;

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

/**
 * 분신(복사 메시) 하나 : 구간 노티파이 Play Copy Mesh Animation (ROP)이 만든 임시 메시 컴포넌트들
 * (원작 LAnimNotifyState_PlayCopyMeshAnimation, 장미검 손잡이 페이블에서 숨긴 본체 대신 날아다니는 분신)
 */
USTRUCT()
struct FROPCopyMeshInstance
{
    GENERATED_BODY()

public:
    /* 만든 구간의 몽타주 인스턴스 ID (끝에서 짝짓기) */
    UPROPERTY()
    int32 SourceId = INDEX_NONE;

    /* 몸 복사본, 딸린 메시 복사본, 무기 복사본 (끝에서 전부 없앤다) */
    UPROPERTY()
    TArray<TObjectPtr<UMeshComponent>> Components;
};