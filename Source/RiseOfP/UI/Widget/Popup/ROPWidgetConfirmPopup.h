// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetConfirmPopup.generated.h"

class UROPViewModelConfirmPopup;
class UROPWidgetKeyButton;
class UWidgetAnimation;

/**
 * 확인 팝업 위젯 베이스 (제목 + 안내 문구 + 확인 / 취소)
 *
 * 원작은 빈 팝업 틀(UIW_Popup)에 배경·모듈·키 버튼을 실행 중에 로직으로 끼워 넣는다 (그 로직은 원작 데이터에 없다).
 * 여기서는 같은 원작 부품을 위젯 BP에 미리 배치해 둔다 : 배경 UIW_BG_Center, 제목 UIW_Module_TitleText, 안내 UIW_Module_InfoText, 키 UIW_Btn_Key.
 *
 * 확인 팝업 ViewModel(UROPViewModelConfirmPopup)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed, 다른 화면보다 위),
 * ViewModel이 열리면 제목·안내 문구를 읽어 보이고, 닫히면 숨긴다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 입력 : Enter / Space 또는 확인 버튼 클릭 → ViewModel.Confirm(),  Esc / Backspace 또는 취소 버튼 클릭 → ViewModel.Cancel()
 *  - 화면 전체를 덮어 아래 화면의 마우스 입력을 막는다
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Module_Title : 제목 모듈(원작 UIW_Module_TitleText). 그 안의 TitleTextName(Text_Title) 리치 텍스트에 제목을 넣는다
 *  - Module_Info  : 안내 모듈(원작 UIW_Module_InfoText). 그 안의 InfoTextName(Text_Info) 리치 텍스트에 안내 문구를 넣는다
 *  - Btn_Confirm / Btn_Cancel : 키 안내 버튼(UROPWidgetKeyButton). 보여 줄 키 그림과 문구는 위젯 BP의 각 버튼 인스턴스에서 정한다
 *    ViewModel의 Buttons에 따라 숨긴다 (확인만 = 취소 숨김, 없음 = 둘 다 숨김)
 *  - Busy         : 처리 중 표시(원작 UIW_Indicator 등). 버튼이 없는 팝업(처리 중 안내)에서만 보인다
 *
 * 열림 연출 : 위젯 애니메이션 Ani_Open (있으면 열릴 때 처음부터 재생). 닫힐 때는 바로 사라진다.
 * 입력 모드(UI 전용)·커서는 AROPHUD가 맡는다. 이 위젯은 열릴 때 키보드 포커스만 스스로 가져온다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetConfirmPopup : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetConfirmPopup(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [Member Functions]
public:
    UFUNCTION(BlueprintCallable, Category = "Popup")
    void Confirm();

    UFUNCTION(BlueprintCallable, Category = "Popup")
    void Cancel();

protected:
    /* 팝업이 열리거나 닫혔을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Popup")
    void OnPopupOpenChanged(bool bIsOpen);

private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel 값이 바뀜 */
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshOpen();
    void RefreshTexts();

    /* ViewModel의 Buttons에 맞춰 키 버튼·처리 중 표시를 보이거나 숨긴다 */
    void RefreshButtons();

    /* 모듈 위젯 안의 리치 텍스트에 형식을 씌운 문구를 넣는다 */
    void SetModuleText(UUserWidget* Module, FName TextWidgetName, const FText& Format, const FText& Text);

    /* 키 입력을 받도록 이 위젯에 포커스를 준다 (열려 있을 때만) */
    void FocusPopup();
#pragma endregion

#pragma region [Member Variables]
private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelConfirmPopup> ViewModel;

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Module_Title;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Module_Info;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Confirm;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Cancel;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Busy;

    /* 전역 컬렉션에서 확인 팝업 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::ConfirmPopupViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Popup")
    FName ViewModelName = TEXT("ConfirmPopup");

    /* 모듈 위젯 안에서 문구를 넣을 리치 텍스트 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Popup")
    FName TitleTextName = TEXT("Text_Title");

    UPROPERTY(EditDefaultsOnly, Category = "Popup")
    FName InfoTextName = TEXT("Text_Info");

    /* 문구에 씌우는 리치 텍스트 형식 ({0} = 문구, 스타일 이름은 UIDT_TextStyle 행. 원작 모듈의 기본 문구와 같은 스타일) */
    UPROPERTY(EditDefaultsOnly, Category = "Popup")
    FText TitleFormat = FText::FromString(TEXT("<Title_M>{0}</>"));

    UPROPERTY(EditDefaultsOnly, Category = "Popup")
    FText InfoFormat = FText::FromString(TEXT("<Info_M>{0}</>"));

    /* 열림 연출. 위젯 BP에 같은 이름의 애니메이션이 있으면 열릴 때 재생한다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Open;
#pragma endregion
};
