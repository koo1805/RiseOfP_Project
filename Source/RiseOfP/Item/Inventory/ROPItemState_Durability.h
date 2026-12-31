// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Item/Inventory/ROPInventoryContainer.h>
#include "ROPItemState_Durability.generated.h"

/* 무기 내구도 단계 (원작 예리도 Fine / Bad / Break) */
UENUM(BlueprintType)
enum class EROPDurabilityStage : uint8
{
    /* 경고 비율 초과 */
    Normal,

    /* 경고 비율 이하 */
    Warning,

    /* 0이 된 뒤 경고 비율을 넘길 때까지 */
    Broken,
};

/*
 * 무기 내구도 상태 (값과 규칙)
 *  - 상태가 없는 무기는 최대치로 본다. 처음 닳을 때 만들어진다.
 *  - 0이 되면 파손되고, 경고 비율을 넘게 수리해야 풀린다. 0에서도 수리할 수 있다 (원작은 0이면 그라인더로 수리할 수 없다).
 *  - 맵을 옮기면 버린다 → 최대치로 돌아간다.
 * 최대치는 무기마다 다르므로(FROPItemProperty_Weapon::MaxDurability) 부르는 쪽이 넘긴다.
 */
USTRUCT()
struct FROPItemState_Durability : public FROPItemState
{
    GENERATED_BODY()

public:
    /* 최대치 대비 경고 비율 (원작 _sharpness_bad_point 2500 / 합계 10000) */
    static constexpr float WarningRatio = 0.25f;

public:
    virtual EROPItemStateLifetime GetLifetime() const override { return EROPItemStateLifetime::Map; }

    float GetCurrent() const { return Current; }

    EROPDurabilityStage GetStage(float MaxDurability) const
    {
        if (bBroken)
        {
            return EROPDurabilityStage::Broken;
        }

        return Current > MaxDurability * WarningRatio ? EROPDurabilityStage::Normal : EROPDurabilityStage::Warning;
    }

    /* 값을 바꾸고 파손 여부를 다시 정한다. 바뀐 것이 있으면 true */
    bool SetCurrent(float NewCurrent, float MaxDurability)
    {
        const float PreviousCurrent = Current;
        const bool bWasBroken = bBroken;

        Current = FMath::Clamp(NewCurrent, 0.f, MaxDurability);
        if (Current <= 0.f)
        {
            bBroken = true;
        }
        else if (Current > MaxDurability * WarningRatio)
        {
            bBroken = false;
        }

        return PreviousCurrent != Current || bWasBroken != bBroken;
    }

private:
    UPROPERTY()
    float Current = 0.f;

    UPROPERTY()
    bool bBroken = false;
};

/* 무기 내구도 조회 결과 (표시, 판정용) */
struct FROPDurabilityInfo
{
    float Current = 0.f;
    float Max = 0.f;
    EROPDurabilityStage Stage = EROPDurabilityStage::Normal;

    float GetRatio() const { return Max > 0.f ? Current / Max : 1.f; }
};
