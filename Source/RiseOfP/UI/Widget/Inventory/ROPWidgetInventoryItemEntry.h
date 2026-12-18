#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include <FieldNotificationId.h>
#include "ROPWidgetInventoryItemEntry.generated.h"

class UImage;
class UTextBlock;
class UROPViewModelInventoryItem;

DECLARE_MULTICAST_DELEGATE(FROPOnItemSlotClicked);

/**
 * 인벤토리 칸 위젯 베이스 (원작 Common/UIW_ListItem_ItemSmall / ItemLarge / Weapon)
 *
 * TileView 항목 = UROPViewModelInventoryItem. 아이템 ViewModel 알림을 직접 구독한다.
 * 칸 위젯은 재사용되므로 다음 항목이 들어올 때와 NativeOnEntryReleased에서 반드시 구독을 푼다.
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - IconImageName(기본 Img_Icon) : 무기 BP는 Img_Blade로 바꾼다
 *  - Text_Count  : 가방 수량 (ShouldShowQuantity일 때만)
 *  - Img_Equip / Img_New_Dot
 *  - Selected    : UIW_Fx_ListBtn_Bg. 안의 Img_Select는 선택 중, Img_Hover는 마우스를 올린 동안
 * 가방 수량 0(IsDepleted)이면 아이콘·수량을 DepletedOpacity로 그린다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetInventoryItemEntry : public UROPUserWidget,
                                                 public IUserObjectListEntry
{
    GENERATED_BODY()
    
public:
    /* 목록 항목이 아니라 창에 배치한 장비 슬롯으로 쓴다.
     * 빈 칸도 호버·선택이 보이고, 클릭을 OnSlotClicked로 알리며, 장착 표시는 숨긴다 */
    void InitAsSlot();

    /* 슬롯에 보일 아이템 (없으면 빈 칸) */
    void SetSlotItem(UROPViewModelInventoryItem* InItem);

    void SetSlotSelected(bool bInSelected);

    /* 슬롯 모드에서 왼쪽 버튼으로 눌렀을 때 */
    FROPOnItemSlotClicked OnSlotClicked;

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeDestruct() override;
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
    virtual void NativeOnEntryReleased() override;
    virtual void NativeOnItemSelectionChanged(bool bIsSelected) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void BindItem(UROPViewModelInventoryItem* InItem);
    void UnbindItem();
    void HandleItemFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshAll();
    void RefreshIcon();
    void RefreshQuantity();
    //void RefreshBagFull();
    void RefreshDepleted();
    void RefreshEquipped();
    void RefreshNew();

    void SetPartShown(FName PartName, bool bShown) const;

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Count;

    // UPROPERTY(meta = (BindWidgetOptional))
    // TObjectPtr<UWidget> Img_Max;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Equip;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_New_Dot;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Selected;

    /* 아이콘 Image 이름 (작은/큰 칸 : Img_Icon, 무기 칸 : Img_Blade) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FName IconImageName = TEXT("Img_Icon");

    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FName SelectWidgetName = TEXT("Img_Select");

    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FName HoverWidgetName = TEXT("Img_Hover");

    /* 가방 수량 0일 때 아이콘·수량 불투명도 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float DepletedOpacity = 0.35f;
    
    /* 쓰지 않는 원작 부품 (교체·보정·전환 표시 등). 초기화 때 숨긴다 
     * - Img_Max     : 장비의 강화치가 최대일 때 표시 (현재는 미사용) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    TArray<FName> UnusedWidgetNames = { TEXT("Img_Change"), TEXT("Img_Transition"), TEXT("Img_Correction"), TEXT("Img_X"), TEXT("Img_ExistingPart"), TEXT("Img_Max") };

private:
    UPROPERTY(Transient)
    TObjectPtr<UImage> IconImage;

    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelInventoryItem> Item;
    
private:
    /* 장비 슬롯으로 쓰는 칸인지 플래그 값 (InitAsSlot) */
    bool bIsSlot = false;
};