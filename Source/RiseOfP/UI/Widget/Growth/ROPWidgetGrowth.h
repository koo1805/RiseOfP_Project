// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <FieldNotificationId.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include <UI/ViewModel/ROPViewModelGrowth.h>
#include "ROPWidgetGrowth.generated.h"

class UPanelWidget;
class UTextBlock;
class UROPWidgetGrowthButton;
class UROPWidgetGrowthPreviewRow;
class UROPWidgetGrowthStat;
class UROPWidgetKeyButton;

/**
 * 강화 창 위젯 베이스 (원작 Character/UIW_CharacterUpgrade)
 *
 * 창 ViewModel(기반 창이 처리)과 Growth ViewModel(전역 컬렉션 "Growth")을 본다.
 * 누가 열었는지는 모른다. AROPHUD::OpenWindow로 열고 닫기 키로 닫는다.
 *
 * 키 : W·S / ↑·↓ 줄 이동, A·D / ←·→ 내리기·올리기 (누르고 있으면 반복)
 *      Enter·Space 스탯 줄에서는 강화 버튼으로 이동, 강화 버튼에서는 확정.  Esc·Backspace 닫기 (임시 편집은 버린다)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGrowth : public UROPWidgetWindow
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
    void BindGrowthViewModel();
    void UnbindGrowthViewModel();
    void HandleGrowthFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshStats();
    void RefreshSummary();
    void RefreshNotice();

    /* Panel을 Rows 수만큼의 줄로 채운다 (줄 위젯은 다시 쓴다). 비어 있으면 Group을 숨긴다 */
    void RefreshPreviewPanel(UPanelWidget* Panel, UWidget* Group, const TArray<FROPGrowthPreviewRow>& Rows);

    /* 번호 = 스탯 줄 0 ~ N-1, N = 강화 버튼 */
    void SelectIndex(int32 NewIndex);
    int32 GetButtonIndex() const;

    void HandleStatClicked(int32 Index);
    void HandleStepRequested(int32 Index, int32 Delta);
    void HandleUpgradeClicked(int32 Index);

    /* Enter·Space 또는 선택 버튼 : 스탯 줄이면 강화 버튼으로 옮기고, 강화 버튼이면 확정한다 */
    void HandleSelectPressed();
    void HandleDecreasePressed();
    void HandleIncreasePressed();

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetGrowthButton> Btn_Upgrade;

    /* 레벨 : 현재 → 예상 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_Level;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_PlannedLevel;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_PlannedLevel;

    /* 필요 에르고 / 보유 에르고 → 강화 뒤 남는 에르고 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Require_Value;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_CurrentErgo_Value;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Arrow;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_RemainErgo_Value;

    /* 더 올릴 수 있는 레벨 수 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_LevelupPositive;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_LevelupPossible;

    /* 능력치 미리보기 줄이 들어갈 곳 (VerticalBox) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UPanelWidget> Box_Preview;

    /* 무기 공격력 미리보기 (줄이 없으면 숨는다) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Weapon_Attribute;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UPanelWidget> Box_WeaponPreview;

    /* 거절·응답 없음·초기화 안내 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Notice;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Select;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Decrease;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Increase;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Back;

    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    TSubclassOf<UROPWidgetGrowthPreviewRow> PreviewRowClass;

    /* 스탯 줄 위젯 이름 앞부분 (뒤에 0부터 번호. 원작 Base_0 ~ Base_5) */
    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FString StatWidgetPrefix = TEXT("Base_");

    /* AROPHUD::GrowthViewModelName과 같아야 한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FName GrowthViewModelName = TEXT("Growth");

    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FLinearColor NormalErgoColor = FLinearColor(FColor(230, 230, 230));

    /* 에르고가 모자랄 때 (원작 CL_Negative) */
    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FLinearColor NotEnoughErgoColor = FLinearColor(FColor(220, 124, 74));

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelGrowth> GrowthViewModel;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPWidgetGrowthStat>> StatWidgets;

    int32 SelectedIndex = 0;
};