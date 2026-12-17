#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetQuickSlotItem.generated.h"

class UImage;
class UTextBlock;
class UROPViewModelInventoryItem;

/**
 * 퀵슬롯 칸 하나 (원작 HUD/UIW_DPad_Item)
 * 아이템 ViewModel 알림(아이콘, 수량, 흐림)을 직접 구독한다. 상위 위젯(UROPWidgetQuickSlot)이 SetItem / SetSelected를 부른다
 *  - Img_Icon / Text_Count : 아이콘, 가방 수량 (ShouldShowQuantity이고 bQuantityShown일 때)
 *  - SelectedWidgetNames   : 선택 강조 (Img_Selected, Img_Selected_Bg)
 *  - 가방 수량 0(IsDepleted)이면 아이콘·수량을 DepletedOpacity로 그린다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetQuickSlotItem : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* 같은 객체면 무시. null이면 빈칸 */
    void SetItem(UROPViewModelInventoryItem* InItem);
    void SetSelected(bool bSelected);

    /* 작은 사각형은 수량을 숨긴다 */
    void SetQuantityShown(bool bShown);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeDestruct() override;

private:
    void UnbindItem();
    void HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshAll();
    void RefreshIcon();
    void RefreshQuantity();
    void RefreshDepleted();

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Icon;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Count;

    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    TArray<FName> SelectedWidgetNames = { TEXT("Img_Selected"), TEXT("Img_Selected_Bg") };

    /* 항상 보이는 바탕 (원작은 기본 Collapsed이고 SetItem에서 켠다) */
    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    TArray<FName> AlwaysShownWidgetNames = { TEXT("SlotBg_Belt") };

    /* 쓰지 않는 원작 부품 (보조가방 바탕, 키 아이콘, 입력·전환 효과, 펄스 충전) */
    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot")
    TArray<FName> UnusedWidgetNames = { TEXT("SlotBg_Pouch"), TEXT("Img_Key"), TEXT("Img_Input_Fx"), TEXT("Img_Transition"),
                                        TEXT("Img_FirstSlot_Fx1"), TEXT("Img_FirstSlot_Fx2"), TEXT("Group_Recharge") };

    UPROPERTY(EditDefaultsOnly, Category = "QuickSlot", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DepletedOpacity = 0.35f;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelInventoryItem> Item;

    bool bQuantityShown = true;
};