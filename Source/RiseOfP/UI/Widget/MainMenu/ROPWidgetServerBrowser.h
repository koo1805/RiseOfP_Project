// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetServerBrowser.generated.h"

class UListView;
class UTextBlock;
class UWidgetAnimation;
class UROPViewModelServerBrowser;
class UROPWidgetKeyButton;

/**
 * 서버 목록 화면 위젯 베이스 (메인 메뉴. 원작 Lobby/UIW_LoadLevel의 창 모양을 빌린 UIW_ServerBrowser)
 *
 * 서버 목록 ViewModel(UROPViewModelServerBrowser)의 View. 메인 메뉴 HUD가 미리 만들어 두고(평소 Collapsed),
 * ViewModel이 열리면 보이고, 닫히면 숨긴다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUDMainMenu가 위젯보다 먼저 등록)
 *  - 위·아래(방향키, W / S) : 서버 이동,  Enter / Space 또는 줄 클릭 : 접속 요청
 *    R / F5 : 새로고침,  Esc : 게임 종료 요청
 *  - 팝업이 떠 있는 동안(bInputSuspended)은 보이는 채로 입력만 받지 않고, 팝업이 닫히면 포커스를 다시 가져온다
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - List_Server : ListView, 항목 위젯 = UROPWidgetServerBrowserEntry 자식
 *  - Text_Status : TextBlock, 목록 대신 보일 안내 (비어 있으면 숨긴다)
 *  - Btn_Join / Btn_Refresh / Btn_Quit : 키 안내 버튼(UROPWidgetKeyButton). 마우스로 눌러도 같은 동작
 *
 * 열림·닫힘 연출 : 위젯 애니메이션 Ani_Open / Ani_Close (있으면 재생).
 *   닫힐 때 Ani_Close가 있으면 다 재생한 뒤 숨긴다 (그동안 입력은 받지 않는다). 없으면 바로 숨긴다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetServerBrowser : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetServerBrowser(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [Member Functions]
public:
    /* 선택된 서버에 접속을 요청한다 */
    UFUNCTION(BlueprintCallable, Category = "ServerBrowser")
    void JoinSelected();

    UFUNCTION(BlueprintCallable, Category = "ServerBrowser")
    void Refresh();

    UFUNCTION(BlueprintCallable, Category = "ServerBrowser")
    void Quit();

private:
    void BindViewModel();
    void UnbindViewModel();
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    void RefreshOpen();
    void RefreshItems();
    void RefreshStatus();
    void RefreshInputSuspended();

    /* 닫힘 연출이 끝나면 (그사이 다시 열리지 않았으면) 숨긴다 */
    UFUNCTION()
    void HandleCloseAnimationFinished();

    /* 키 입력을 받도록 이 위젯에 포커스를 준다 (열려 있고 입력이 멈추지 않았을 때만) */
    void FocusBrowser();

    /* 입력을 받는 중인지 (열려 있고 팝업이 없음) */
    bool CanReceiveInput() const;

    void MoveSelection(int32 Delta);
    void HandleItemClicked(UObject* Item);
    int32 GetSelectedIndex() const;
#pragma endregion

#pragma region [Member Variables]
protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Server;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Status;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Join;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Refresh;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Quit;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Open;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Close;

private:
    /* 전역 컬렉션에서 서버 목록 ViewModel을 찾을 때 쓰는 이름 (AROPHUDMainMenu::ServerBrowserViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "ServerBrowser")
    FName ViewModelName = TEXT("ServerBrowser");

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelServerBrowser> ViewModel;

    FDelegateHandle ItemClickedHandle;
#pragma endregion
};
