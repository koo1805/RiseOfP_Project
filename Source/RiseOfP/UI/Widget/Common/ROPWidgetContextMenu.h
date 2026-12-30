// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetContextMenu.generated.h"

class UVerticalBox;
class UROPWidgetContextMenuEntry;

/* 고른 항목 번호 (OpenMenu에 넘긴 배열 순서) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnContextMenuConfirmed, int32);

/**
 * 작은 선택 메뉴 위젯 베이스 (원작 UIW_ContextMenu)
 *
 * 창 위젯의 루트 CanvasPanel에 전체 크기로, 맨 위에 배치한다. 평소에는 숨어 있다.
 * 포커스는 창이 계속 가진다 : 메뉴가 열려 있는 동안 창이 받은 키를 HandleMenuKey로 넘긴다.
 *  - W / S / 위 / 아래 : 이동 (끝에서 멈춘다),  Space / Enter : 선택,  Esc / Backspace : 닫기
 *  - 마우스 : 움직이면 선택, 클릭하면 실행, 메뉴 바깥을 누르면 닫기
 *
 * 위젯 BP 구성
 *  - Menu    : 메뉴 상자. 루트 CanvasPanel의 자식 (앵커 왼쪽 위, Size To Content)
 *  - ListBox : VerticalBox, 항목이 들어갈 자리
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetContextMenu : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* 항목을 채우고 연다. Position = 메뉴 왼쪽 위, AreaSize = 메뉴가 벗어나지 않을 영역 (둘 다 창의 로컬 좌표) */
    void OpenMenu(const TArray<FText>& Labels, const FVector2D& Position, const FVector2D& AreaSize);
    void CloseMenu();

    bool IsMenuOpen() const { return bMenuOpen; }

    /* 메뉴가 열려 있는 동안 창이 받은 키를 처리한다 */
    void HandleMenuKey(const FKeyEvent& InKeyEvent);

    /* 항목을 골랐을 때 (메뉴를 닫은 뒤에 알린다) */
    FROPOnContextMenuConfirmed OnConfirmed;

protected:
    virtual void NativeOnInitialized() override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
    void SelectEntry(int32 Index);
    void ConfirmEntry(int32 Index);

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UWidget> Menu;

    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UVerticalBox> ListBox;

    UPROPERTY(EditDefaultsOnly, Category = "Menu")
    TSubclassOf<UROPWidgetContextMenuEntry> EntryClass;

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UROPWidgetContextMenuEntry>> Entries;

    int32 SelectedIndex = INDEX_NONE;
    bool bMenuOpen = false;
};