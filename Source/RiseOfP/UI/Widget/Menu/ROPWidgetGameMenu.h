// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>

#include "GameplayTagContainer.h"
#include "ROPWidgetGameMenu.generated.h"

class UROPWidgetKeyButton;
class UROPWidgetInventoryItemEntry;
class UROPViewModelEquipment;
class UROPViewModelGameMenu;
class UPanelWidget;
class UTextBlock;
class UWidgetAnimation;

/**
 * ESC 메뉴 위젯 베이스 (원작 UIW_HUD_Menu의 부모)
 *
 * ESC 메뉴 ViewModel(UROPViewModelGameMenu)의 View. 원작처럼 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel이 열리면 보이고 닫히면 숨긴다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 메뉴 버튼 = MenuButtonGroup(Group_Menu) 패널의 자식 위젯들 (원작 UIW_HUD_Menu_Btn). 버튼의 BP 변수에서
 *    열 창 이름(WidgetName), 제목(Title), 설명(Desc)을 이름으로 읽는다
 *  - 입력 : ← → / A D 로 버튼 이동, Enter / Space 또는 클릭 → ViewModel.RequestWindow(열 창 이름),
 *           Esc / Backspace → ViewModel.RequestClose(). 마우스를 올리면 그 버튼이 선택된다
 *  - 선택된 버튼은 그 안의 SelectedImageName(Img_Selected) 이미지를 보인다. 선택이 바뀌면 Text_Title / Text_Desc를 채운다
 *
 * 열림 연출 : 위젯 애니메이션 Ani_Visible (원작, 있으면 열릴 때 처음부터 재생). 닫힐 때는 바로 사라진다.
 * 입력 모드(UI 전용)·커서는 AROPHUD가 맡는다. 이 위젯은 열릴 때 키보드 포커스만 스스로 가져온다.
 * 위에 창(장비·인벤토리 등)이 떠 있는 동안(ViewModel 입력 멈춤)은 숨고, 그 창이 닫히면 다시 보인다.
 * 벨트·파우치 칸은 아직 아무것도 하지 않는다 (원작 위젯 배치만).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGameMenu : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetGameMenu(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeOnInitialized() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [Member Functions]
protected:
    /* 메뉴가 열리거나 닫혔을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "GameMenu")
    void OnMenuOpenChanged(bool bIsOpen);

private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshOpen();

    /* 메뉴 버튼 목록을 다시 모은다 (MenuButtonGroup의 자식 위젯) */
    void CollectMenuButtons();

    /* Index번 버튼을 선택한다 (선택 표시, 제목·설명 갱신) */
    void SelectButton(int32 Index);

    /* 선택된 버튼의 창을 연다 */
    void ActivateSelectedButton();

    /* 마우스가 올라가 있는 버튼 번호 (없으면 INDEX_NONE) */
    int32 FindHoveredButton() const;

    /* 버튼 위젯의 BP 변수 값을 이름으로 읽는다 */
    FName GetButtonName(const UUserWidget* Button) const;
    FText GetButtonText(const UUserWidget* Button, FName PropertyName) const;

    /* 키 입력을 받도록 이 위젯에 포커스를 준다 (열려 있을 때만) */
    void FocusMenu();
    
    /* 벨트 칸 : 장비 ViewModel(전역 컬렉션 "Equipment")의 퀵슬롯 아이템을 보여 준다 (퀵슬롯 교체 지원) */
    void InitBelt();
    void BindEquipmentViewModel();
    void UnbindEquipmentViewModel();
    void HandleEquipmentFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
    void RefreshBelt();
    
    /* 선택된 버튼의 표시와 제목·설명을 맞춘다 (선택이 없으면 비운다) */
    void RefreshButtonSelection();
    
    /* 선택을 옮긴다. DeltaX = 같은 줄 좌우, DeltaY = 위아래 (메뉴 버튼 → 상단 벨트 → 하단 벨트) */
    void MoveSelection(int32 DeltaX, int32 DeltaY);

    /* 지금 쓰는 벨트 칸을 줄별로 모은다 (상단, 하단 순서. 칸이 없는 줄은 뺀다) */
    TArray<TArray<FGameplayTag>> BuildBeltRows() const;

    /* 마우스가 올라가 있는 벨트 칸 (없으면 빈 태그) */
    FGameplayTag FindHoveredBeltSlot() const;

    /* 벨트 칸을 선택한다. 메뉴 버튼 선택은 풀린다 */
    void SelectBeltSlot(const FGameplayTag& SlotTag);

    /* 벨트 칸을 누르면 선택하고 바로 아이템 목록을 연다 */
    void HandleBeltSlotClicked(FGameplayTag SlotTag);

    /* 칸 선택 표시와 안내(아이템 이름, 등록·해제 키)를 맞춘다 */
    void RefreshBeltSelection();

    /* 선택한 칸에 넣을 아이템 목록을 연다 (장비 창) */
    void RequestBeltItemSelect();

    /* 선택한 칸의 아이템을 해제한다 */
    void RequestBeltUnequip();
#pragma endregion

#pragma region [Member Variables]
private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelGameMenu> ViewModel;

    /* 메뉴 버튼 (MenuButtonGroup의 자식 순서) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UUserWidget>> MenuButtons;

    int32 SelectedIndex = INDEX_NONE;
    
    /* 퀵슬롯 벨트 관련 변수 */
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelEquipment> EquipmentViewModel;

    UPROPERTY(Transient)
    TMap<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>> BeltWidgets;
    
    /* 선택한 벨트 칸. 메뉴 버튼을 고르는 중이면 빈 태그 */
    FGameplayTag SelectedBeltTag;

protected:
    /* 메뉴 버튼을 담은 패널 (원작 Group_Menu) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UPanelWidget> Group_Menu;

    /* 선택한 메뉴의 제목·설명 (원작 Equip_Info 안) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Title;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Desc;

    /* 전역 컬렉션에서 ESC 메뉴 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::GameMenuViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu")
    FName ViewModelName = TEXT("GameMenu");

    /* 버튼 위젯의 BP 변수 이름 (원작 UIW_HUD_Menu_Btn) */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu")
    FName ButtonWindowNameProperty = TEXT("WidgetName");

    UPROPERTY(EditDefaultsOnly, Category = "GameMenu")
    FName ButtonTitleProperty = TEXT("Title");

    UPROPERTY(EditDefaultsOnly, Category = "GameMenu")
    FName ButtonDescProperty = TEXT("Desc");

    /* 버튼 위젯 안에서 선택 표시로 켤 이미지 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu")
    FName SelectedImageName = TEXT("Img_Selected");

    /* 열림 연출 (원작). 위젯 BP에 같은 이름의 애니메이션이 있으면 열릴 때 재생한다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Visible;
    
    /* AROPHUD::EquipmentViewModelName과 같아야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu|Belt")
    FName EquipmentViewModelName = TEXT("Equipment");

    /* 벨트 칸 위젯 이름 → 퀵슬롯 */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu|Belt", meta = (Categories = "Item.EquipmentSlots.QuickSlots"))
    TMap<FName, FGameplayTag> BeltSlotTags;
    
    /* 선택한 벨트 칸 안내 (원작 Item_Info). 칸을 골랐을 때만 보인다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Item_Info;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_ItemName;

    /* 키 안내 (표시 전용) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Change;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Unequip;

    /* 아이템 목록을 띄울 창 (AROPHUD::WindowClasses의 이름) */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu|Belt")
    FName EquipmentWindowName = TEXT("Equipment");

    /* 해제 키 */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu|Belt")
    FKey UnequipKey = EKeys::R;

    /* 쓰지 않는 원작 벨트 칸. 초기화 때 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "GameMenu|Belt")
    TArray<FName> UnusedBeltNames = { TEXT("Belt1_3"), TEXT("Belt1_4"), TEXT("Belt2_3"), TEXT("Belt2_4") };
#pragma endregion
};
