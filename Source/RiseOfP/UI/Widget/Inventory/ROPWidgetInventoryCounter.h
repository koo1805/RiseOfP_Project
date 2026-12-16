#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetInventoryCounter.generated.h"

class UTextBlock;
class UROPViewModelInventoryItem;

/**
 * 가방/창고 수량 카운터 베이스 (원작 Common/UIW_HasItem_Counter)
 *  - Text_InBag_Value    : "가방 수량 / 최대 수량"
 *  - Text_InLocker_Value : 창고 수량 (MaxStackCount를 넘겨 보관된 수량, StorageQuantity).
 *                          기본 아이템은 창고에 보관할 수 없으므로 LockerUnavailableText를 보인다
 * 보일지 말지는 인벤토리 창이 ShouldShowQuantityCounter로 정한다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetInventoryCounter : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* 선택된 아이템을 넘긴다 (null이면 0 / 0) */
    void SetItem(UROPViewModelInventoryItem* InItem);

protected:
    virtual void NativeDestruct() override;

private:
    void UnbindItem();
    void HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
    void Refresh();

protected:
    UPROPERTY(meta = (BindWidgetOptional))
        TObjectPtr<UTextBlock> Text_InBag_Value;

    UPROPERTY(meta = (BindWidgetOptional))
        TObjectPtr<UTextBlock> Text_InLocker_Value;

    /* 가방 수량 형식 ({Count}, {Max}) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
        FText BagFormat = NSLOCTEXT("ROPInventory", "BagCountFormat", "{Count} / {Max}");
    
    /* 창고에 보관할 수 없는 아이템(기본 아이템)의 창고 칸 문구. 에디터에서 String Table 항목으로 바꿀 수 있다 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FText LockerUnavailableText = NSLOCTEXT("ROPInventory", "LockerUnavailable", "보관함 보관 불가");

private:
    UPROPERTY(Transient)
        TObjectPtr<UROPViewModelInventoryItem> Item;
};