// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <FieldNotificationId.h>
#include "ROPWidgetListMenu.generated.h"

class UListView;
class UTextBlock;
class UROPViewModelListMenu;
class UWidgetAnimation;

/**
 * 목록형 메뉴 위젯 베이스 (원작 UIW_NPCDialog : 원작은 NPC 대화 선택지와 별바라기 메뉴에 같은 창을 쓴다)
 *
 * 목록 메뉴 ViewModel(UROPViewModelListMenu)의 View. 메인 HUD 위젯 안에 미리 배치해 두고(평소 Collapsed),
 * ViewModel이 열리면 내용을 읽어 보이고, 닫히면 숨긴다. 위젯을 만들거나 내용을 넣어 주는 쪽은 없다.
 *  - ViewModel은 전역 컬렉션(Global Viewmodel Collection)에서 ViewModelName으로 찾는다 (AROPHUD가 위젯보다 먼저 등록)
 *  - 표시 : bIsOpen / MenuName / MenuDescription / Items 변경을 받아 반영
 *  - 입력 : 고르기 → ViewModel.SelectEntry(태그),  닫기 → ViewModel.RequestClose()
 *    위·아래(방향키, W / S) : 항목 이동,  Enter / Space / E 또는 항목 클릭 : 고르기,  Esc / Backspace : 닫기 요청
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다)
 *  - List_Answer : ListView, 항목 위젯 = UROPWidgetListMenuEntry 자식 (원작 UIW_ListItem_Answer)
 *  - Text_Name   : TextBlock, 메뉴 주인의 이름 (별바라기·NPC 이름. 없어도 됨)
 *  - Text_Desc   : TextBlock 또는 RichTextBlock, 설명 문구 (없어도 됨)
 *
 * 열림 연출 : 위젯 애니메이션 Ani_Open (있으면 열릴 때 처음부터 재생. 메뉴 내용이 서서히 나타난다).
 *  화면 암전·어둡게는 이 위젯이 아니라 화면 페이드 위젯(UROPWidgetScreenFade)이 맡는다.
 *  - 열린 뒤 InputLockTime 동안은 고르기·닫기·항목 이동 입력을 받지 않는다 (나타나는 도중에 눌린 키로 메뉴가 넘어가지 않게)
 *  - 닫힐 때는 애니메이션 없이 바로 사라진다 (원작도 닫는 순간 한 번에 사라진다)
 *
 * 입력 모드(UI 전용)·커서·HUD 구역 숨김은 AROPHUD가 맡는다. 이 위젯은 열릴 때 키보드 포커스만 스스로 가져온다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetListMenu : public UROPUserWidget
{
    GENERATED_BODY()

public:
    UROPWidgetListMenu(const FObjectInitializer& ObjectInitializer);

private:
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;
    virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

#pragma region [Member Functions]
public:
    /* 지금 선택된 항목을 고른다 */
    UFUNCTION(BlueprintCallable, Category = "Menu")
    void ConfirmSelection();

    /* 닫기를 요청한다 */
    UFUNCTION(BlueprintCallable, Category = "Menu")
    void RequestClose();

protected:
    /* 메뉴가 열리거나 닫혔을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Menu")
    void OnMenuOpenChanged(bool bIsOpen);

private:
    /* 전역 컬렉션에서 ViewModel을 찾아 값 변경을 구독하고 지금 값으로 맞춘다 */
    void BindViewModel();
    void UnbindViewModel();

    /* ViewModel 값이 바뀜 */
    void HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);

    /* ViewModel 값을 위젯에 넣는다 */
    void RefreshOpen();

    /* ViewModel의 bInputSuspended에 맞춘다 : 멈춘 동안 숨기고, 풀리면 다시 보이며 포커스를 가져온다 */
    void RefreshInputSuspended();

    /* 키 입력을 받도록 이 위젯에 포커스를 준다 (열려 있을 때만) */
    void FocusMenu();

    /* 열린 뒤 입력 잠금 시간이 지났는지 */
    bool IsInputUnlocked() const;
    void RefreshTexts();
    void RefreshItems();

    /* 선택을 Delta만큼 옮긴다 (끝에서 반대쪽으로 넘어간다) */
    void MoveSelection(int32 Delta);

    void HandleItemClicked(UObject* Item);

    int32 GetSelectedIndex() const;
#pragma endregion

#pragma region [Member Variables]
protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UListView> List_Answer;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Name;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Text_Desc;

    /* 전역 컬렉션에서 목록 메뉴 ViewModel을 찾을 때 쓰는 이름 (AROPHUD::ListMenuViewModelName과 같아야 한다) */
    UPROPERTY(EditDefaultsOnly, Category = "Menu")
    FName ViewModelName = TEXT("ListMenu");

    /* 열림 연출 (메뉴 내용이 나타남). 위젯 BP에 같은 이름의 애니메이션이 있으면 열릴 때 재생한다 */
    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Open;

    /* 열린 뒤 이 시간(초) 동안은 입력을 받지 않는다. Ani_Open에서 메뉴가 다 나타나는 시각에 맞춘다 */
    UPROPERTY(EditDefaultsOnly, Category = "Menu", meta = (ClampMin = "0"))
    float InputLockTime = 0.3f;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPViewModelListMenu> ViewModel;

    FDelegateHandle ItemClickedHandle;

    /* 마지막으로 열린 시각 (월드 실제 시간, 초) */
    double OpenedTime = 0.0;
#pragma endregion
};
