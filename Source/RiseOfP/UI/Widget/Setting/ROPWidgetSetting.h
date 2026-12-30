// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/Common/ROPWidgetWindow.h>
#include "ROPWidgetSetting.generated.h"

class UROPViewModelSetting;
class UROPWidgetKeyButton;
class UROPWidgetSettingRow;

/**
 * 설정 창 위젯 베이스 (원작 Setting/UIW_Setting). BP_HUD의 WindowClasses에 "Setting"으로 등록한다.
 *
 * 탭 하나 = 패널 하나(BP Tabs의 PanelName), 항목 하나 = 패널 안의 UROPWidgetSettingRow 하나.
 * 항목을 누르면 ViewModel(UROPViewModelSetting)에 알리기만 하고, 실제 처리는 AROPHUD가 한다.
 * 새 탭(소리, 카메라 등)은 BP에 패널과 항목을 놓고 Tabs에 추가한 뒤, 항목의 동작을 HandleRowClicked 등에 연결한다.
 * 확인 팝업은 메인 HUD 안에 있어 이 창에 가려지므로, 창 안에도 UIW_ConfirmPopup을 하나 둔다 (같은 ViewModel을 본다).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetSetting : public UROPWidgetWindow
{
    GENERATED_BODY()

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual void NativeOnTabRequested(int32 TabIndex) override;

#pragma region [Rows]
private:
    /* 전역 컬렉션에서 설정 뷰모델을 찾는다 */
    void FindSettingViewModel();

    /* 지금 탭의 패널에서 항목을 다시 모으고 첫 항목을 고른다 */
    void RefreshRows();
    void UnbindRows();

    /* Index번 항목을 고른다 (끝에서는 반대쪽 끝으로 돈다) */
    void SelectRow(int32 Index);

    void HandleRowHovered(UROPWidgetSettingRow* Row);
    void HandleRowClicked(UROPWidgetSettingRow* Row);
    void HandleBackClicked();
#pragma endregion

#pragma region [Member Variables]
protected:
    /* 나가기 탭 : 타이틀 화면 (원작 Exit_1) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetSettingRow> Exit_1;

    /* 나가기 탭 : 게임 종료 (원작 Exit_2) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetSettingRow> Exit_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Back;

    /* 전역 컬렉션에서 찾을 설정 뷰모델 이름 (AROPHUD::SettingViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Setting")
    FName SettingViewModelName = TEXT("Setting");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelSetting> SettingViewModel;

    /* 지금 탭의 항목 (패널 안의 순서) */
    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPWidgetSettingRow>> Rows;

    int32 SelectedRowIndex = INDEX_NONE;
#pragma endregion
};
