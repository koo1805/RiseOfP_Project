// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include "ROPWidgetListMenuEntry.generated.h"

class UTextBlock;

/**
 * 목록형 메뉴의 항목 위젯 베이스 (원작 UIW_ListItem_Answer)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Label    : TextBlock, 항목 문구
 *  - Selected : 선택 표시 위젯(원작 UIW_Fx_Listbar). 그 안의 SelectImageName(Img_Select)을 선택 중에만,
 *               HoverGroupName(Group_Hover)을 마우스를 올린 동안에만 보인다
 *
 * 마우스를 올려도 선택은 바뀌지 않는다 (원작처럼 호버 표시와 선택 표시가 따로다. 선택은 키보드 또는 클릭).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetListMenuEntry : public UROPUserWidget, 
                                            public IUserObjectListEntry
{
    GENERATED_BODY()

protected:
    /* IUserObjectListEntry */
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
    virtual void NativeOnItemSelectionChanged(bool bIsSelected) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

    /* 선택 표시가 바뀌었을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Menu")
    void OnSelectionVisualChanged(bool bIsSelected);

private:
    void RefreshSelectionVisual(bool bIsSelected);
    void SetHoverVisible(bool bVisible);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Selected;

    /* Selected 위젯 안에서 선택 중에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Menu")
    FName SelectImageName = TEXT("Img_Select");

    /* Selected 위젯 안에서 마우스를 올린 동안에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Menu")
    FName HoverGroupName = TEXT("Group_Hover");
};
