// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include "ROPItemDropComponent.generated.h"

struct FROPDropItem;
class AROPItemPickup;
class UROPItemDropData;

/**
 * 아이템 드랍 (몬스터, 보물 상자에 추가)
 * 몬스터가 죽거나 상자가 열리면 서버에서 한 번 불린다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPItemDropComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPItemDropComponent();

    /* 서버 : 드랍 테이블을 추첨해 직접 지급하거나 소유 액터 발밑 바닥에 떨어뜨린다 */
    void DropItems();
    
    /* 서버 : DropItems와 같지만 픽업을 지정한 위치(월드)에 그대로 놓는다. 바닥을 찾지 않는다 */
    void DropItemsAt(const FVector& SpawnLocation);
    
private:
    /* 소유 액터 아래의 바닥 위치. 바닥이 없으면 액터 위치 */
    FVector FindGroundLocation() const;
    
    /* 서버 : 지정한 위치에 픽업 하나를 스폰한다 */
    void SpawnPickup(const TArray<FROPDropItem>& Items, const FVector& SpawnLocation) const;

private:
    UPROPERTY(EditDefaultsOnly, Category = "Drop")
    TObjectPtr<UROPItemDropData> DropTable;
    
    /* 떨어뜨릴 픽업 BP */
    UPROPERTY(EditDefaultsOnly, Category = "Drop")
    TSubclassOf<AROPItemPickup> PickupClass;
};