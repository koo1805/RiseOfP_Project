// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "ROPItemEnums.generated.h"

/* 아이템 속성 발동 시점 */
UENUM(BlueprintType)
enum class EROPItemPropertyTrigger : uint8
{
    /* 장착했을때 발동 */
    OnEquip,

    /* 장착해제했을때 발동 */
    OnUnequip,

    /* 활성화했을때 발동 */
    OnActivate,

    /* 비활성화되었을때 발동 */
    OnDeactive,

    /* 사용했을때 발동 */
    OnUse
};

/* 아이템 보유 방식 (AddItem이 항목을 어떻게 만들지 정한다) */
UENUM(BlueprintType)
enum class EROPItemStackType : uint8
{
    /* 겹침 : 가방 항목은 ItemId당 하나. MaxStackCount까지 가방에, 넘치는 수량은 창고(StorageQuantity)로 (투척물 등) */
    Stackable,

    /* 단일 보유 : ItemId당 항목 하나, 수량 1. 이미 있으면 더 추가하지 않는다 (재사용 기본 아이템, 리전 암) */
    Unique,

    /* 개체별 : 얻을 때마다 수량 1인 새 항목. 항목마다 상태가 다를 수 있다 (무기) */
    Instance
};

/*
 * 인벤토리 섹션의 칸 모양 (원작 UIW_ItemEntry_Small / Large / Weapon).
 * 레이아웃 에셋(UROPInventoryUILayoutData)의 섹션마다 정하고, 섹션 위젯이 이 값으로 칸 위젯을 고른다.
 */
UENUM(BlueprintType)
enum class EROPInventoryEntryType : uint8
{
    Small  UMETA(DisplayName = "Small"),   // 소모품
    Large  UMETA(DisplayName = "Large"),   // 리전 암, 의상
    Weapon UMETA(DisplayName = "Weapon"),  // 무기 (강화 수치 등 추가 표시)
};