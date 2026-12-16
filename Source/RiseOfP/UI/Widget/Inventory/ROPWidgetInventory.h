// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include <UI/Defines/ROPUIEnums.h>
#include <FieldNotificationId.h>
#include "ROPWidgetInventory.generated.h"

class UROPWidgetInventoryCounter;
class UScrollBox;
class USizeBox;
class UTileView;
class UROPViewModelInventory;
class UROPViewModelInventorySection;
class UROPViewModelInventoryItem;
class UROPWidgetItemInfo;
class UROPWidgetKeyButton;

/* 칸 종류별 고정 목록 그룹의 위젯 이름 규칙 (예 : ListSmall_Group / SmallList_SubTitle_1 / List_Small_1) */
USTRUCT()
struct FROPInventoryListGroupNames
{
    GENERATED_BODY()

    FROPInventoryListGroupNames() = default;
    FROPInventoryListGroupNames(const FName& InGroupName, const FString& InSubTitlePrefix, const FString& InListPrefix)
        : GroupName(InGroupName), SubTitlePrefix(InSubTitlePrefix), ListPrefix(InListPrefix)
    {
    }

    /* 그룹 ScrollBox 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FName GroupName;

    /* 소제목 위젯 이름 앞부분 (뒤에 1부터 번호) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FString SubTitlePrefix;

    /* TileView 이름 앞부분 (뒤에 1부터 번호) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FString ListPrefix;
};

/* 고정 목록 한 칸 : 소제목 + (SizeBox로 감싼) TileView. 섹션 하나를 배정받는다 */
USTRUCT()
struct FROPInventoryListSlot
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TObjectPtr<UWidget> SubTitle;

    UPROPERTY(Transient)
    TObjectPtr<UTileView> List;

    /* TileView를 감싼 SizeBox (높이 = 줄 수 × 칸 높이) */
    UPROPERTY(Transient)
    TObjectPtr<USizeBox> SizeBox;

    /* 지금 배정된 섹션. 없으면 숨김 */
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelInventorySection> Section;
};

/* 칸 종류 하나의 고정 목록 그룹 */
USTRUCT()
struct FROPInventoryListGroup
{
    GENERATED_BODY()

    UPROPERTY(Transient)
    TObjectPtr<UScrollBox> Group;

    UPROPERTY(Transient)
    TArray<FROPInventoryListSlot> Slots;
};

/**
 * 인벤토리 창 위젯 베이스 (원작 Inventory/UIW_Inventory)
 *
 * 창 ViewModel(UROPViewModelWindow, 기반 창이 처리)과 Inventory ViewModel(UROPViewModelInventory, 전역 컬렉션 "Inventory") 두 개를 본다.
 *  - Construct : Inventory ViewModel을 찾아 AddView(첫 탭·첫 아이템으로 초기화) → 구독 → 지금 값으로 전부 맞춘다
 *  - Destruct  : 구독 해제 → RemoveView. 캐시와 인벤토리 구독은 HUD가 유지한다
 *  - 탭 : ViewModel의 Tabs로 실행 중 탭(PanelName 없음)을 만든다. 탭 요청은 ViewModel.SelectTab으로 넘기고,
 *         SelectedTabIndex 알림을 받아 ApplyTabSelection으로 반영한다 (선택 상태의 기준은 ViewModel)
 *
 * 목록 : 원작의 고정 목록을 그대로 쓴다 (칸 종류별 그룹 ScrollBox 3개가 같은 자리에 겹쳐 있다)
 *  - 초기화 때 이름 규칙(ListGroupNames)으로 그룹마다 소제목 + TileView 쌍을 1번부터 찾고, TileView를 SizeBox로 감싼다
 *    (엔진 TileView는 원하는 높이가 한 줄뿐이라 SizeBox 높이 = ceil(칸 수 / ColumnCount) × 칸 높이로 맞춘다)
 *  - 지금 탭의 섹션 EntryType으로 그룹 하나만 보인다. 섹션을 앞 칸부터 배정하고, 넘치거나 EntryType이 다르면 경고 후 생략
 *  - 섹션 Items가 바뀌면(같은 섹션 안 추가·삭제) 그 칸만 다시 채운다
 *
 * 선택 : SelectedItem이 바뀌면 TileView 선택, ItemInfo(아이템 + 섹션 제목), 카운터 표시, 정보 페이지 버튼을 맞추고 그 칸이 보이게 스크롤
 * 키   : 방향키 / W A S D = 칸 이동 (위아래는 섹션을 넘어 같은 열로), ItemInfoPageKey = 정보 페이지 넘기기.
 *        그 밖의 키는 기반 창 (Q / E 탭, Esc / Backspace 닫기)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - ListSmall_Group / ListLarge_Group / ListWeapon_Group 와 그 안의 소제목·TileView (이름은 ListGroupNames)
 *  - UIW_NoContents : 지금 탭이 비었을 때
 *  - ItemInfo : UROPWidgetItemInfo 자식 (UIW_ItemInfo_Full)
 *  - HasItem_Counter : 카운터 수량 연결
 *  - Btn_ItemInfo (정보 페이지 넘기기, 두 페이지 이상일 때만 보임), Btn_Back (닫기)
 *  - 탭 부품(List_Tab, Btn_Tab_LeftKey / RightKey)은 기반 창 것을 쓴다. BP 기본값 Tabs는 비워 둔다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetInventory : public UROPWidgetWindow
{
    GENERATED_BODY()

public:
    UROPWidgetInventory(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual void NativeOnTabRequested(int32 TabIndex) override;

private:
#pragma region [ViewModel]
    /* 전역 컬렉션에서 ViewModel을 찾아 AddView, 구독하고 지금 값으로 맞춘다 */
    void BindInventoryViewModel();
    void UnbindInventoryViewModel();
    void HandleInventoryFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
    void HandleSectionFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
#pragma endregion

#pragma region [Refresh]
    void RefreshTabs();
    void RefreshSelectedTab();
    void RefreshSections();
    void RefreshSelectedItem();
    void RefreshEmpty();
    void RefreshCounterVisibility();
    void RefreshItemInfoButton();
#pragma endregion

#pragma region [List]
    /* 이름 규칙으로 그룹·칸을 찾고 TileView를 SizeBox로 감싼다 (한 번) */
    void InitListGroups();

    /* TileView를 SizeBox로 감싼다. 이미 SizeBox 안이면 그것을 쓴다 */
    USizeBox* WrapInSizeBox(UTileView* List);

    /* 모든 칸의 섹션 배정·구독을 풀고 그룹을 숨긴다 */
    void ClearAllSlots();

    /* 칸에 배정된 섹션으로 소제목·아이템·높이를 채운다 */
    void FillSlot(FROPInventoryListSlot& ListSlot);

    /* 지금 보이는 그룹 (없으면 null) */
    FROPInventoryListGroup* GetActiveGroup();

    /* 칸 클릭 → ViewModel.SelectItem (이미 선택된 칸이어도 부른다 : 새 아이템 표시를 끈다) */
    void HandleListItemClicked(UObject* Item);
#pragma endregion

#pragma region [Input]
    /* 선택 칸을 옮긴다. DeltaX = 좌우(보이는 순서대로 이전/다음), DeltaY = 위아래(줄 단위, 같은 열) */
    void MoveSelection(int32 DeltaX, int32 DeltaY);

    void HandleItemInfoClicked();
    void HandleBackClicked();
#pragma endregion

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> UIW_NoContents;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetItemInfo> ItemInfo;

    /* 가방/창고 수량 카운터 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetInventoryCounter> HasItem_Counter;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_ItemInfo;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Back;

    /* 전역 컬렉션에서 Inventory ViewModel을 찾을 때 쓰는 이름 (AROPHUD::InventoryViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FName InventoryViewModelName = TEXT("Inventory");

    /* 칸 종류별 고정 목록 이름 규칙 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    TMap<EROPInventoryEntryType, FROPInventoryListGroupNames> ListGroupNames;

    /* TileView 한 줄의 칸 수 (높이 계산과 위아래 이동에 쓴다. TileView 폭 / 칸 폭과 맞춰야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory", meta = (ClampMin = "1"))
    int32 ColumnCount = 5;

    /* 소제목 위젯(UIW_SubTitle) 안의 글자 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FName SubTitleTextName = TEXT("Text_SubTitle");

    /* 정보 페이지 넘기기 키 (Btn_ItemInfo의 키 그림과 맞춘다) */
    UPROPERTY(EditDefaultsOnly, Category = "Inventory")
    FKey ItemInfoPageKey = EKeys::F;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelInventory> InventoryViewModel;

    UPROPERTY(Transient)
    TMap<EROPInventoryEntryType, FROPInventoryListGroup> ListGroups;

    EROPInventoryEntryType ActiveEntryType = EROPInventoryEntryType::Small;
    bool bHasActiveGroup = false;
};