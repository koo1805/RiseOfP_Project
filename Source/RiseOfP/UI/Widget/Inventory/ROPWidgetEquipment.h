#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <FieldNotificationId.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include "ROPWidgetEquipment.generated.h"

class UROPViewModelInventoryItem;
class USizeBox;
class UTextBlock;
class UTileView;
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

/* 퀵슬롯 장비 변경 후보 목록의 섹션 하나 : 소제목 + (SizeBox로 감싼) TileView */
USTRUCT()
struct FROPCandidateSection
{
    GENERATED_BODY()

    UPROPERTY(Transient)
        TObjectPtr<UWidget> SubTitle;

    UPROPERTY(Transient)
        TObjectPtr<UTileView> List;

    /* 높이 = 줄 수 × 칸 높이 */
    UPROPERTY(Transient)
        TObjectPtr<USizeBox> SizeBox;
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
    
#pragma region [SelectItem]
    /* 소제목 + TileView 쌍을 찾아 섹션으로 쓰고, 남는 쌍은 숨긴다 (한 번) */
    void InitCandidateSections();

    /* TileView를 같은 자리에서 SizeBox로 감싼다 */
    USizeBox* WrapInSizeBox(UTileView* List);

    /* 후보를 섹션별로 나눈다 (섹션 위젯 수를 넘으면 마지막 섹션에 모은다) */
    TArray<TArray<UROPViewModelInventoryItem*>> BuildCandidateGroups() const;
    
    /* 지금 슬롯의 후보를 큰 칸 목록으로 보이는지 (의상) */
    bool UsesLargeCandidateList() const;

    /* 슬롯 보기 ↔ 아이템 고르기 화면 전환 */
    void RefreshSelectMode();
    void RefreshCandidates();
    void RefreshSelectedCandidate();

    /* 장착·해제 버튼의 문구와 표시 */
    void RefreshEquipButtons();

    void HandleCandidateClicked(UObject* Item);
    void MoveCandidateSelection(int32 DeltaX, int32 DeltaY);

    /* 슬롯 보기 : 목록 열기 / 고르는 중 : 장착 요청 */
    void HandleEquipClicked();
    void HandleUnequipClicked();

    bool IsSelectingItem() const;

    /* 아이템을 고를 수 있는 슬롯인지 (퀵슬롯, 의상) */
    bool CanSelectItemForSlot() const;
#pragma endregion

    void HandleBackClicked();
    
    /* ESC 메뉴에서 연 경우 : 그 슬롯의 목록부터 보인다. 열었으면 true */
    bool TryBeginQuickSelect();

    /* 슬롯 칸이 들어 있는 탭 번호 (없으면 INDEX_NONE) */
    int32 FindTabOfSlot(const FGameplayTag& SlotTag) const;

protected:
#pragma region [SelectItem-Variables]
    /* 아이템 고르기 화면, 슬롯 보기에서는 숨긴다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Inven_Group;
    
    /* 상단 탭 바. 고르기 화면의 제목과 자리가 겹치므로 고르는 동안 숨긴다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Tab;

    /* 후보 목록의 최대 섹션 수 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment", meta = (ClampMin = "1", ClampMax = "10"))
    int32 MaxCandidateSections = 3;

    /* 섹션 소제목 위젯(UIW_SubTitle) 안의 글자 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName CandidateSubTitleTextName = TEXT("Text_SubTitle");
    
    /* 소제목 위젯 이름 → 아이콘. 없는 소제목은 아이콘 자리를 비워 둔다 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    TMap<FName, TSoftObjectPtr<UTexture2D>> SubTitleIcons;

    /* 소제목 위젯(UIW_SecondTitle_Icon) 안의 아이콘 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName SubTitleIconName = TEXT("Img_Icon");

    /* 후보가 없을 때 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> NoContents;

    /* 고르기 화면 제목 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Inven;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Equip;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Unequip;

    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FText SelectItemTitle = NSLOCTEXT("ROPEquipment", "SelectItemTitle", "아이템 선택");

    /* 해제 키. 키 그림 행 이름(UIDT_TextImage)과 맞춘다 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FKey UnequipKey = EKeys::R;

    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName EquipKeyImageName = TEXT("SpaceBar");

    UPROPERTY(EditDefaultsOnly, Category = "Equipment")
    FName UnequipKeyImageName = TEXT("R");

    /* 후보 목록 한 줄의 칸 수 */
    UPROPERTY(EditDefaultsOnly, Category = "Equipment", meta = (ClampMin = "1"))
    int32 CandidateColumnCount = 5;
#pragma endregion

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
    
    /* 후보 목록 - 소모품 중에서도 하위 태그가 존재 (ex. 기본 아이템, 투척물, ...) */
    UPROPERTY(Transient)
    TArray<FROPCandidateSection> CandidateSections;
    
    /* 큰 칸 후보 목록 (List_InvenItemLarge). 스스로 스크롤하므로 섹션처럼 SizeBox로 감싸지 않는다 */
    UPROPERTY(Transient)
    TObjectPtr<UTileView> LargeCandidateList;
    
private:
    /* ESC 메뉴에서 연 창인지. 장착하거나 뒤로 가면 슬롯 보기 대신 창을 닫는다 */
    bool bQuickSelect = false;
};