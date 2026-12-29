// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetLegionArmExchange.generated.h"

class UListView;
class UPanelWidget;
class UTextBlock;
class UTileView;
class UTexture2D;
class UROPViewModelLegionArmExchange;
class UROPWidgetInventoryItemEntry;
class UROPWidgetItemInfo;
class UROPWidgetKeyButton;
class UROPWidgetLegionArmFeature;

/**
 * 리전 암 교체 화면 (원작 UIW_SlaveArm_Equipment, 호텔의 공작 기계)
 *
 * 교체 화면 ViewModel(UROPViewModelLegionArmExchange)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel이 열리면 나타나고 닫히면 숨는다. 입력 모드·커서·HUD 숨김은 AROPHUD가 맡고, 이 위젯은 키보드 포커스만 스스로 가져온다.
 *  - 첫 화면(Group_SlaveArmDepth1) : 지금 장착한 리전 암의 칸, 이름, 공격력, 기능 설명
 *  - 팔 고르기(Group_SlaveArmDepth2) : 갖고 있는 리전 암 목록과 고른 팔의 정보 창
 *  - 입력 : Space / Enter 또는 버튼 → 첫 화면에서는 팔 고르기로, 팔 고르기에서는 장착.  방향키 / WASD 또는 칸 클릭 → 팔 선택
 *           첫 화면의 칸 클릭 → 팔 고르기로.  이미 고른 칸을 다시 클릭 → 장착
 *           Esc / Backspace → 팔 고르기에서는 첫 화면으로, 첫 화면에서는 닫기 요청
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Slot_SlaveArm_0     : 장착한 리전 암 칸 (UIW_Slot_Large)
 *  - Text_SlaveArm_Name  : 이름
 *  - List_Abilities      : 능력치 줄 ListView (UIW_ListItem_Stat_Normal)
 *  - List_Reinforceinfo  : 기능 설명 줄을 넣는 패널. 첫 줄은 리전 암 자체의 이름과 설명, 그 아래가 기능이다
 *  - Text_Slot           : 팔 고르기 제목
 *  - List_InvenItemLarge : 리전 암 목록 TileView (UIW_ListItem_ItemLarge)
 *  - ItemInfo_Arm        : 고른 팔의 정보 창 (UIW_ItemInfo_Full)
 *  - Btn_Equip / Btn_Back : 고르기·장착 / 뒤로 버튼
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetLegionArmExchange : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetLegionArmExchange(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [ViewModel]
private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshOpen();

    /* 이 위젯에 포커스를 준다 (열려 있고 입력이 멈추지 않았을 때만). 방금 나타난 프레임에는 못 받는 경우가 있어 다음 틱에 한 번 더 한다 */
    void RequestFocus();
    void FocusScreen();
#pragma endregion

#pragma region [Equipped Arm]
private:
    void RefreshEquippedArm();
    void RefreshAbilities();
    void RefreshFeatures();
#pragma endregion

#pragma region [Select Arm]
private:
    /* 첫 화면 ↔ 팔 고르기 */
    void RefreshSelecting();

    void RefreshArms();
    void RefreshSelectedArm();

    /* 고르기 / 장착 버튼의 문구와 표시 (지금 장착한 팔을 고른 동안에는 숨긴다) */
    void RefreshEquipButton();

    void HandleArmClicked(UObject* Item);

    /* 칸이 만들어질 때 장착 표시 그림을 넣는다 (칸 위젯에는 자리만 있고 그림이 비어 있다) */
    void HandleArmEntryGenerated(UUserWidget& EntryWidget);

    /* 목록에서 선택을 옮긴다 (끝에서 멈춘다) */
    void MoveSelection(int32 Delta);
#pragma endregion

private:
    void HandleEquipClicked();
    void HandleBackClicked();

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetInventoryItemEntry> Slot_SlaveArm_0;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_SlaveArm_Name;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Abilities;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UPanelWidget> List_Reinforceinfo;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_SlaveArmDepth1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_SlaveArmDepth2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Slot;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTileView> List_InvenItemLarge;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetItemInfo> ItemInfo_Arm;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Equip;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Back;

    /* 목록 한 줄의 칸 수 (위아래 이동에 쓴다) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm", meta = (ClampMin = "1"))
    int32 ColumnCount = 5;

    /* 기능 설명 한 줄 위젯 (UIW_SlaveArm_List) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    TSubclassOf<UROPWidgetLegionArmFeature> FeatureWidgetClass;

    /* 기능 설명 줄의 아이콘 (위에서부터) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    TArray<TObjectPtr<UTexture2D>> FeatureIcons;

    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    FText AttackPowerLabel = NSLOCTEXT("ROPLegionArm", "AttackPower", "물리 공격력");

    /* 정보 창의 분류 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    FText CategoryLabel = NSLOCTEXT("ROPLegionArm", "Category", "리전 암");

    /* 목록에서 장착 중인 팔의 표시 그림과, 그림을 넣을 칸 안의 Image 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    TObjectPtr<UTexture2D> EquippedMark;

    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    FName EquippedMarkImageName = TEXT("Img_Equip");

    /* 쓰지 않는 원작 부품 (무게, 능력 보정, 해제 버튼 등). 초기화 때 숨긴다 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    TArray<FName> UnusedWidgetNames;

    /* 전역 컬렉션에서 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::LegionArmExchangeViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    FName ViewModelName = TEXT("LegionArmExchange");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelLegionArmExchange> ViewModel;
};
