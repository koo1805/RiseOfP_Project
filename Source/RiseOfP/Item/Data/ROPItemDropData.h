// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <Item/Defines/ROPItemStructs.h>
#include "ROPItemDropData.generated.h"

/**
 * 몬스터 드랍 테이블
 *  - GuaranteedItems : 항상 전부 드랍 (MaxDropCount에 포함하지 않는다)
 *  - DropGroups      : MaxDropCount번 추첨. 매번 묶음 하나 또는 드랍 없음
 *
 * DropChance 합은 1 이하여야 하고, 1에서 모자란 만큼이 드랍 없음 확률이다.
 */
UCLASS()
class RISEOFP_API UROPItemDropData : public UDataAsset
{
    GENERATED_BODY()

#if WITH_EDITOR
public:
    virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

public:
    /**
     * 드랍 결과를 뽑는다. 목록마다 같은 아이템은 수량을 합친다.
     *  - OutDirectItems : 모든 플레이어의 인벤토리에 바로 지급할 아이템
     *  - OutPickupItems : 픽업으로 떨어뜨릴 아이템 (선착순)
     */
    void RollDrops(TArray<FROPDropItem>& OutDirectItems, TArray<FROPDropItem>& OutPickupItems) const;

private:
    /* 묶음 하나를 뽑는다. 드랍 없음이면 nullptr */
    const FROPDropGroup* RollGroup() const;

    /* 묶음 안에서 아이템 하나를 뽑는다. 뽑을 것이 없으면 nullptr */
    static const FROPDropItem* RollItem(const FROPDropGroup& Group);

    static void AddDropItem(TArray<FROPDropItem>& OutItems, const FROPDropItem& NewItem);

private:
    /* 확정 드랍 */
    UPROPERTY(EditDefaultsOnly, Category = "Drop|Guaranteed")
    TArray<FROPDropItem> GuaranteedItems;

    /* true면 확정 드랍을 모든 플레이어의 인벤토리에 바로 지급한다. false면 픽업에 담는다 (선착순) */
    UPROPERTY(EditDefaultsOnly, Category = "Drop|Guaranteed")
    bool bGrantGuaranteedDirectly = false;

    /* 확률 추첨 횟수 = 확률 드랍 최대 개수. 0이면 확정 드랍만 */
    UPROPERTY(EditDefaultsOnly, Category = "Drop|Random", meta = (ClampMin = "0", UIMin = "0"))
    int32 MaxDropCount = 1;

    /* 확률 드랍 묶음 */
    UPROPERTY(EditDefaultsOnly, Category = "Drop|Random")
    TArray<FROPDropGroup> DropGroups;
};