// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include "ROPWidgetTravelChapterTab.generated.h"

class UImage;

/**
 * 이동 화면의 챕터 탭 위젯 베이스 (원작 UIW_ListItem_ChapterTab)
 *
 * 탭 목록(UROPWidgetTravel의 List_Tab)의 항목. 항목 데이터 = UROPUITravelChapterItem.
 * 선택은 목록의 선택 상태를 그대로 따른다 (선택을 바꾸는 것은 UROPWidgetTravel → ViewModel).
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Img_TabNum                  : Image, 탭 그림 (챕터의 TabIcon. 선택 중이면 SelectedIconColor, 아니면 NormalIconColor)
 *  - Img_Select_1 / Img_Select_2 : 선택 밑줄. 선택 중에만 보인다
 *  - Img_Hover                   : 마우스를 올렸을 때만 보인다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetTravelChapterTab : public UROPUserWidget,
                                               public IUserObjectListEntry
{
    GENERATED_BODY()

private:
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
    virtual void NativeOnItemSelectionChanged(bool bIsSelected) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

protected:
    /* 선택 표시가 바뀌었을 때 (BP에서 연출을 더할 때) */
    UFUNCTION(BlueprintImplementableEvent, Category = "Travel")
    void OnSelectionVisualChanged(bool bIsSelected);

private:
    void RefreshSelectionVisual(bool bIsSelected);
    void SetHoverVisible(bool bVisible);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_TabNum;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Select_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Select_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Hover;

    /* 선택 중 / 평소 탭 그림 색 (원작 값 : 선택 밑줄의 붉은색 / 위젯의 기본 색) */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FLinearColor SelectedIconColor = FLinearColor(0.791298f, 0.039546f, 0.039546f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FLinearColor NormalIconColor = FLinearColor(0.262251f, 0.226966f, 0.184475f, 1.f);
};
