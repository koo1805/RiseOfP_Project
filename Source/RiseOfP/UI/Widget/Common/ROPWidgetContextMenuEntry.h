// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetContextMenuEntry.generated.h"

class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FROPOnContextMenuEntryEvent);

/**
 * 선택 메뉴의 항목 위젯 베이스 (원작 UIW_ContextMenu_Btn)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Label        : TextBlock, 항목 문구
 *  - Img_Selected : 선택 중에만 보이는 표시
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetContextMenuEntry : public UROPUserWidget
{
    GENERATED_BODY()

public:
    void SetLabel(const FText& InLabel);
    void SetEntrySelected(bool bInSelected);

    /* 왼쪽 버튼으로 눌렀을 때 */
    FROPOnContextMenuEntryEvent OnEntryClicked;

    /* 마우스를 이 항목 위에서 움직였을 때 */
    FROPOnContextMenuEntryEvent OnEntryHovered;

protected:
    virtual void NativeOnInitialized() override;
    virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Selected;
};