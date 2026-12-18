#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <FieldNotificationId.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include "ROPWidgetEquipment.generated.h"

class UROPWidgetItemInfo;
class UROPViewModelEquipment;
class UROPWidgetInventoryItemEntry;
class UROPWidgetKeyButton;

/* 창에 배치한 칸 위젯 이름과 장비 슬롯 */
USTRUCT()
struct FROPEquipmentSlotBinding
{
    GENERATED_BODY()

    FROPEquipmentSlotBinding() = default;
    FROPEquipmentSlotBinding(const FName& InWidgetName, const FGameplayTag& InSlotTag, int32 InRow)
        : WidgetName(InWidgetName), SlotTag(InSlotTag), Row(InRow)
    {
    }

    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName WidgetName;

    UPROPERTY(EditDefaultsOnly, Category = "Equipment", meta = (Categories = "Item.EquipmentSlots"))
    FGameplayTag SlotTag;
    
    /* 키 이동에 쓰는 줄 번호. 같은 줄의 칸은 배열에서 왼쪽부터 이어서 둔다 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    int32 Row = 0;
};

/**
 * 장비 창 위젯 베이스 (원작 Equipment/UIW_Equipment)
 *
 * 창 ViewModel(기반 창이 처리)과 Equipment ViewModel(전역 컬렉션 "Equipment")을 본다.
 *  - 탭 : BP 기본값 Tabs의 PanelName(Equip_Group / Belt_Group)으로 기반 창이 패널을 바꾼다. 탭을 바꾸면 그 탭의 첫 슬롯을 고른다
 *  - 슬롯 : SlotBindings로 칸과 슬롯을 잇는다. 인벤토리가 쓰지 않는 슬롯의 칸은 숨긴다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetEquipment : public UROPWidgetWindow
{
    GENERATED_BODY()

public:
    UROPWidgetEquipment(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeOnTabRequested(int32 TabIndex) override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
#pragma region [ViewModel]
    void BindEquipmentViewModel();
    void UnbindEquipmentViewModel();
    void HandleEquipmentFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
#pragma endregion

#pragma region [Slots]
    void InitSlots();
    void RefreshSlots();
    void RefreshSelectedSlot();

    /* 소제목 위젯에 문구를 넣는다 */
    void InitSubTitles();
    
    /* 지금 탭에서 쓸 수 있는 슬롯을 줄 단위로 모은다 (빈 줄은 없다) */
    TArray<TArray<FGameplayTag>> BuildSlotRows() const;
    
    /* 지금 탭의 패널 안에서 쓸 수 있는 첫 슬롯을 고른다 */
    void SelectFirstSlot();

    void HandleSlotClicked(FGameplayTag SlotTag);
    
    /* 선택 슬롯을 옮긴다. DeltaX = 좌우, DeltaY = 위아래 (같은 열) */
    void MoveSlotSelection(int32 DeltaX, int32 DeltaY);
#pragma endregion
    
#pragma region [ItemInfo]
    /* 선택한 슬롯의 아이템을 정보 창에 넘긴다. 빈 슬롯이면 숨긴다 */
    void RefreshItemInfo();

    void HandleItemInfoClicked();
#pragma endregion

    void HandleBackClicked();

protected:
    /* 아이템 고르기 화면 (3단계에서 사용). 슬롯 보기에서는 숨긴다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Inven_Group;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Back;
    
    /* 선택한 슬롯에 장착된 아이템 정보 (UIW_ItemInfo_Full) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetItemInfo> ItemInfo_Equip;

    /* 정보 페이지 넘기기. 두 페이지 이상일 때만 보인다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_ItemInfo;

    /* 정보 페이지 넘기기 키 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FKey ItemInfoPageKey = EKeys::F;

    /* AROPHUD::EquipmentViewModelName과 같아야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName EquipmentViewModelName = TEXT("Equipment");

    /* 칸 위젯 ↔ 슬롯 (배열 순서 = 첫 슬롯을 찾는 순서) */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    TArray<FROPEquipmentSlotBinding> SlotBindings;
    
    /* 소제목 위젯 이름 → 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    TMap<FName, FText> SubTitleTexts;

    /* 소제목 위젯(UIW_SecondTitle_Icon) 안의 글자 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName SubTitleTextName = TEXT("Text_Title");

    /* 아직 쓰지 않는 원작 칸·소제목. 초기화 때 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    TArray<FName> UnusedWidgetNames;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelEquipment> EquipmentViewModel;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>> SlotWidgets;
};