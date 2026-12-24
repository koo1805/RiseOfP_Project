// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelItemAcquired.generated.h"

class UROPInventoryManagerComponent;
class UROPItemData;
class UTexture2D;
struct FROPDropItem;

/* 획득 팝업 한 줄에 표시할 정보 */
USTRUCT()
struct FROPAcquiredItemInfo
{
    GENERATED_BODY()

public:
    UPROPERTY()
    FText ItemName;

    UPROPERTY()
    TSoftObjectPtr<UTexture2D> Icon;

    UPROPERTY()
    int32 Quantity = 0;

    /* 무기 아이콘은 세로로 길어 다른 이미지에 그린다 */
    UPROPERTY()
    bool bIsWeapon = false;
};

/* 표시할 준비가 된 획득 아이템 (종류마다 한 번) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnItemAcquired, const FROPAcquiredItemInfo& /* Info */);

/**
 * 아이템 획득 알림 ViewModel (전역 컬렉션 "ItemAcquired", 수명은 AROPHUD와 같다)
 * 획득 알림의 ItemId로 이름과 아이콘을 불러와 위젯에 넘긴다.
 * 인벤토리 복제보다 알림이 먼저 올 수 있으므로 인벤토리 항목은 조회하지 않는다
 */
UCLASS()
class RISEOFP_API UROPViewModelItemAcquired : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 같은 아이템을 연속으로 얻어도 매번 알려야 하므로 FieldNotify 대신 이벤트를 쓴다 */
    FROPOnItemAcquired OnItemAcquired;

public:
    /* 획득 이벤트를 구독한다. nullptr이면 해제만 한다 */
    void BindInventory(UROPInventoryManagerComponent* InInventory);
    void UnbindInventory();

private:
    void HandleItemsAcquired(const TArray<FROPDropItem>& AcquiredItems);
    void HandleItemDataLoaded(const FPrimaryAssetId& ItemId, const UROPItemData* ItemData, int32 Quantity);

private:
    TWeakObjectPtr<UROPInventoryManagerComponent> BoundInventory;
    FDelegateHandle ItemsAcquiredHandle;
}; 