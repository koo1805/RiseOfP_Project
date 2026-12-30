// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include <UI/Defines/ROPUIEnums.h>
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
 * 탭 (있으면) : 기본은 위젯 BP 기본값 Tabs. 하위 창은 실행 중에 SetRuntimeTabs로 바꿀 수 있다.
 *  - PanelName이 있는 탭 : 고른 탭의 패널만 보이고 나머지는 숨는다. 비어 있으면 패널 전환 없음
 *  - List_Tab : ListView, 탭 목록 (항목 위젯 = UROPWidgetTabEntry 자식 : 글자 탭 UIW_ListItem_Tab / 아이콘 탭 UIW_ListItem_ImageTab)
 *  - Btn_Tab_LeftKey / Btn_Tab_RightKey : 탭 넘기기 키 안내 버튼 (클릭 = 이전 / 다음 탭)
 *  - 키 : Q = 이전 탭, E = 다음 탭 (끝에서 반대쪽 끝으로 돈다). 창이 열리면 첫 탭
 *  - 탭 요청(Q/E·키 버튼·클릭·SelectTab)은 모두 NativeOnTabRequested로 모인다. 기본 = ApplyTabSelection.
 *    선택 상태를 ViewModel이 가진 창은 이를 재정의해 ViewModel로 넘기고, 알림을 받아 ApplyTabSelection으로 반영한다
 *
 * 열림 연출 : 위젯 애니메이션 Ani_Open (있으면 열릴 때 재생).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetWindow : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetWindow(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

public:
    /* 이 창이 볼 ViewModel을 넘긴다 (HUD가 뷰포트에 올리기 전에 부른다) */
    void SetWindowViewModel(UROPViewModelWindow* InViewModel);

    /* 닫기를 요청한다 (닫기 키, 또는 BP의 뒤로 버튼에서 부른다) */
    UFUNCTION(BlueprintCallable, Category = "Window")
    void RequestClose();

    /* Index번 탭을 요청한다 (범위를 넘으면 반대쪽 끝으로 돈다. 실제 처리는 NativeOnTabRequested) */
    UFUNCTION(BlueprintCallable, Category = "Window")
    void SelectTab(int32 Index);

    int32 GetSelectedTab() const { return SelectedTabIndex; }
    int32 GetTabCount() const { return ActiveTabs.Num(); }

    EROPCharacterRoomView GetCharacterRoomView() const { return CharacterRoomView; }

protected:
    /* 창 입력이 멈추거나 풀렸을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Window")
    void OnWindowInputSuspended(bool bSuspended);

    /* 실행 중에 탭 목록을 바꾼다 (탭을 고르지는 않는다. 이어서 ApplyTabSelection을 부를 것) */
    void SetRuntimeTabs(const TArray<FROPWindowTab>& InTabs);

    /* 탭 요청이 모이는 곳 (TabIndex는 범위 안). 기본 = ApplyTabSelection */
    virtual void NativeOnTabRequested(int32 TabIndex);

    /* 탭 선택을 화면에 반영한다 : PanelName이 있는 탭만 패널 전환, 탭 목록 강조. 범위 밖이면 선택 해제 */
    void ApplyTabSelection(int32 TabIndex);
    
    /* 이 창 위에 다른 창을 연다. 열리면 그 창이 닫힐 때까지 이 창은 숨는다 */
    void OpenWindowOnTop(FName InWindowName);

private:
    void UnbindViewModel();
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* 키 입력을 받도록 이 창에 포커스를 준다 (열려 있고 입력이 멈추지 않았을 때만) */
    void FocusWindow();

    /* 탭 목록 클릭·이전/다음 버튼 연결 (탭이 없어도 연결) */
    void BindTabInputs();

    /* ActiveTabs로 탭 항목을 다시 만든다 (선택은 해제된다) */
    void RebuildTabItems();

    /* 현재 탭에서 Delta만큼 이동을 요청한다 (선택이 없으면 0번) */
    void RequestTabStep(int32 Delta);

    void HandleTabClicked(UObject* Item);
    void HandlePrevTabClicked();
    void HandleNextTabClicked();

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelWindow> ViewModel;

    /* 실제로 쓰는 탭 목록 (기본 = BP Tabs, 하위 창이 SetRuntimeTabs로 교체) */
    UPROPERTY(Transient)
    TArray<FROPWindowTab> ActiveTabs;

    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPUITabItem>> TabItems;

    int32 SelectedTabIndex = INDEX_NONE;

    FDelegateHandle TabClickedHandle;
    
    /* OpenWindowOnTop으로 숨은 동안 true. 돌아올 때 되돌릴 표시 상태도 함께 둔다 */
    bool bHiddenByTopWindow = false;
    ESlateVisibility VisibilityBeforeHidden = ESlateVisibility::SelfHitTestInvisible;

protected:
    /* BP에서 정하는 탭 (비어 있으면 탭 없음). 실행 중 탭을 쓰는 창은 비워 둔다 */
    UPROPERTY(EditDefaultsOnly, Category = "Window")
    TArray<FROPWindowTab> Tabs;

    /* 창 뒤에 내 캐릭터를 보여 줄지 (장비 창 = Equipment) */
    UPROPERTY(EditDefaultsOnly, Category = "Window")
    EROPCharacterRoomView CharacterRoomView = EROPCharacterRoomView::None;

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