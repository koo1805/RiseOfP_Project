// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include "ROPItemDropComponent.generated.h"

struct FROPDropItem;
class AROPItemPickup;
class UROPItemDropData;

/**
 * 아이템 드랍 (몬스터 BP에 추가)
 * 몬스터가 죽으면 서버에서 DropItems()가 한 번 불린다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPItemDropComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPItemDropComponent();

    /* 서버 : 드랍 테이블을 추첨해 직접 지급하거나 픽업으로 떨어뜨린다 */
    void DropItems();
    
private:
    /* 서버 : 몬스터 발밑 바닥에 픽업 하나를 스폰한다 */
    void SpawnPickup(const TArray<FROPDropItem>& Items) const;

private:
    UPROPERTY(EditDefaultsOnly, Category = "Drop")
    TObjectPtr<UROPItemDropData> DropTable;
    
    /* 떨어뜨릴 픽업 BP */
    UPROPERTY(EditDefaultsOnly, Category = "Drop")
    TSubclassOf<AROPItemPickup> PickupClass;
};