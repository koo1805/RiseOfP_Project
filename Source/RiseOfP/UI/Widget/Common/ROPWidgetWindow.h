// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include <UI/Defines/ROPUIStructs.h>
#include "ROPWidgetWindow.generated.h"

class UROPViewModelWindow;
class UWidgetAnimation;
class UListView;
class UROPWidgetKeyButton;
class UROPUITabItem;

/**
 * 전체 화면 창 위젯 베이스 (원작 Common/UIW_Window의 부모 → 장비 UIW_Equipment, 인벤토리 UIW_Inventory 등이 물려받는다)
 *
 * 원작처럼 메인 HUD 위젯에 미리 배치하지 않는다 : AROPHUD가 필요할 때 만들어 뷰포트에 올리고 화면 스택에 넣는다 (AROPHUD::OpenWindow).
 * 창마다 ViewModel(UROPViewModelWindow)을 하나씩 받아 본다 (SetWindowViewModel, 뷰포트에 올리기 전에 HUD가 넘긴다).
 *  - ViewModel이 닫히면 스스로 뷰포트에서 떨어진다
 *  - 입력 : Esc / Backspace → ViewModel.RequestClose(). 그 밖의 키·빈 곳 클릭은 여기서 처리해 게임으로 넘기지 않는다
 *  - 위에 다른 화면이 뜨면 입력이 멈추고, 풀리면 포커스를 다시 가져온다
 *
 * 탭 (있으면) : 위젯 BP 기본값 Tabs에 탭마다 패널 위젯 이름·문구를 넣는다. 고른 탭의 패널만 보이고 나머지는 숨는다.
 *  - List_Tab : ListView, 글자 탭 목록 (항목 위젯 = UROPWidgetTabEntry, 원작 UIW_ListItem_Tab). 클릭하면 그 탭으로
 *  - Btn_Tab_LeftKey / Btn_Tab_RightKey : 탭 넘기기 키 안내 버튼 (클릭 = 이전 / 다음 탭)
 *  - 키 : Q = 이전 탭, E = 다음 탭 (끝에서 반대쪽 끝으로 돈다). 창이 열리면 첫 탭
 *
 * 열림 연출 : 위젯 애니메이션 Ani_Open (있으면 열릴 때 재생).
 * 창 안의 내용(목록·칸)을 채우는 로직은 아직 없다 (원작 배치만).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetWindow : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetWindow(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

public:
    /* 이 창이 볼 ViewModel을 넘긴다 (HUD가 뷰포트에 올리기 전에 부른다) */
    void SetWindowViewModel(UROPViewModelWindow* InViewModel);

    /* 닫기를 요청한다 (닫기 키, 또는 BP의 뒤로 버튼에서 부른다) */
    UFUNCTION(BlueprintCallable, Category = "Window")
    void RequestClose();

    /* Index번 탭을 고른다 (범위를 넘으면 반대쪽 끝으로 돈다) */
    UFUNCTION(BlueprintCallable, Category = "Window")
    void SelectTab(int32 Index);

    int32 GetSelectedTab() const { return SelectedTabIndex; }

protected:
    /* 창 입력이 멈추거나 풀렸을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Window")
    void OnWindowInputSuspended(bool bSuspended);

private:
    void UnbindViewModel();
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 키 입력을 받도록 이 창에 포커스를 준다 (열려 있고 입력이 멈추지 않았을 때만) */
    void FocusWindow();

    /* Tabs로 탭 목록을 채우고 첫 탭을 고른다 */
    void BuildTabs();

    void HandleTabClicked(UObject* Item);
    void HandlePrevTabClicked();
    void HandleNextTabClicked();

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelWindow> ViewModel;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPUITabItem>> TabItems;

    int32 SelectedTabIndex = INDEX_NONE;

    FDelegateHandle TabClickedHandle;

protected:
    /* 탭 (비어 있으면 탭 없음). 고른 탭의 PanelName 위젯만 보인다 */
    UPROPERTY(EditDefaultsOnly, Category = "Window")
    TArray<FROPWindowTab> Tabs;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Tab;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Tab_LeftKey;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UROPWidgetKeyButton> Btn_Tab_RightKey;

    /* 열림 연출. 위젯 BP에 같은 이름의 애니메이션이 있으면 열릴 때 재생한다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Open;
};
