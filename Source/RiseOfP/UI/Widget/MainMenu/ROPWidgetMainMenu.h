// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetMainMenu.generated.h"

class UTextBlock;
class UWidgetAnimation;

DECLARE_MULTICAST_DELEGATE(FROPOnMainMenuPressAnyKey);

/**
 * 메인 메뉴 타이틀 화면 위젯 베이스 (원작 Lobby/UIW_TitleScreen)
 *
 * "계속하려면 아무 키나 누르세요" 안내를 띄우고, 아무 키나 마우스 버튼을 누르면 OnPressAnyKey를 한 번 알린다.
 * 그 뒤 무엇을 띄울지(서버 목록)는 메인 메뉴 HUD(AROPHUDMainMenu)가 정한다.
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Btn_PressButton : 안내 문구를 감싼 위젯 (원작 Btn_PressButton). 안내 중에만 보이고 깜빡인다
 *  - KeyBindText     : TextBlock 또는 RichTextBlock, 안내 문구 (PressAnyKeyText)
 *  - Text_Gamertag   : TextBlock, 오른쪽 위 계정 이름 (SetAccountName)
 *  - Black           : 처음에 화면을 덮는 검은 막. Ani_Intro가 있으면 그 연출로 걷히고, 없으면 바로 숨긴다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetMainMenu : public UROPUserWidget
{
	GENERATED_BODY()

public:
    UROPWidgetMainMenu(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [Member Functions]
public:
    /* 오른쪽 위 계정 이름 (비우면 숨긴다) */
    UFUNCTION(BlueprintCallable, Category = "MainMenu")
    void SetAccountName(const FText& AccountName);

    /* 안내를 다시 띄운다 (다시 아무 키나 기다린다) */
    UFUNCTION(BlueprintCallable, Category = "MainMenu")
    void ShowPressAnyKey();

private:
    /* 안내 중이면 안내를 숨기고 OnPressAnyKey를 알린다 */
    void HandlePressAnyKey();

    void SetPromptVisible(bool bVisible);

    /* 키 입력을 받도록 이 위젯에 포커스를 준다 */
    void FocusTitle();

    /* 시작 연출(Ani_Intro) 재생 중인지. 이 동안은 깜빡임·키 입력을 멈춘다 */
    bool IsIntroPlaying() const;
#pragma endregion

#pragma region [Member Variables]
public:
    FROPOnMainMenuPressAnyKey OnPressAnyKey;

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Btn_PressButton;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> KeyBindText;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Gamertag;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Black;

    /* 시작 연출 (검은 막이 걷힘). 있으면 Construct 때 재생한다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Intro;

    /* 안내 문구 */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu")
    FText PressAnyKeyText;

    /* 안내 문구 깜빡임 (초당 횟수, 0이면 깜빡이지 않음)과 가장 옅을 때 불투명도 */
    UPROPERTY(EditDefaultsOnly, Category = "MainMenu", meta = (ClampMin = "0"))
    float PromptBlinkSpeed = 0.6f;

    UPROPERTY(EditDefaultsOnly, Category = "MainMenu", meta = (ClampMin = "0", ClampMax = "1"))
    float PromptMinOpacity = 0.35f;

private:
    /* 안내 중(아무 키를 기다리는 중)인지 */
    bool bWaitingForKey = false;

    float PromptTime = 0.f;
#pragma endregion
};
