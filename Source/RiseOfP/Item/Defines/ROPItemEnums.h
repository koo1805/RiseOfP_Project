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

/* 무기 공격 유형(베기·찌르기)의 위력 등급. 정보 창에서 아이콘(︽ / = / ︾)으로 보인다 */
UENUM(BlueprintType)
enum class EROPWeaponMotionGrade : uint8
{
    /* 이 공격 방식이 없다 (칸을 숨긴다) */
    None,

    /* 기준보다 약함 (︾) */
    Down,

    /* 기준 (=) */
    Equal,

    /* 기준보다 강함 (︽) */
    Up
};