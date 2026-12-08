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
