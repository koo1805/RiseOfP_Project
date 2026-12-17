#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelQuickSlotBeltGroup.generated.h"

class UROPInventoryManagerComponent;
class UROPViewModelInventory;
class UROPViewModelInventoryItem;

/**
 * 퀵슬롯 벨트 한 줄 (Upper 또는 Lower)
 *  - MainItem     : 활성 슬롯의 아이템 (없으면 null)
 *  - PreviewItems : 활성 슬롯 다음부터 전환 순서대로, 빈 슬롯은 건너뛴다 (작은 사각형)
 *  - bIsSelected  : 지금 선택된 묶음인지 (빨간 강조)
 * 아이템 ViewModel은 인벤토리 ViewModel 캐시의 것을 참조만 한다
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelQuickSlotBeltGroup : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    void Initialize(const FGameplayTag& InGroupTag) { GroupTag = InGroupTag; }

    /* 인벤토리 상태로 다시 계산한다. 바뀐 필드만 알린다. 인자가 null이면 모두 비운다 */
    void Refresh(const UROPInventoryManagerComponent* Inventory, const UROPViewModelInventory* InventoryViewModel);

    const FGameplayTag& GetGroupTag() const { return GroupTag; }
    bool GetIsSelected() const { return bIsSelected; }
    UROPViewModelInventoryItem* GetMainItem() const { return MainItem; }
    const TArray<TObjectPtr<UROPViewModelInventoryItem>>& GetPreviewItems() const { return PreviewItems; }

private:
    void SetIsSelected(bool bNewValue);
    void SetMainItem(UROPViewModelInventoryItem* NewItem);
    void SetPreviewItems(TArray<TObjectPtr<UROPViewModelInventoryItem>>&& NewItems);

private:
    UPROPERTY(BlueprintReadOnly, meta = (AllowPrivateAccess = "true"))
    FGameplayTag GroupTag;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsSelected, meta = (AllowPrivateAccess = "true"))
    bool bIsSelected = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetMainItem, meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UROPViewModelInventoryItem> MainItem;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetPreviewItems, meta = (AllowPrivateAccess = "true"))
    TArray<TObjectPtr<UROPViewModelInventoryItem>> PreviewItems;
};