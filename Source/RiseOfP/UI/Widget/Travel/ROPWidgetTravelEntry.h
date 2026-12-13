// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include "ROPWidgetTravelEntry.generated.h"

class UTextBlock;

/**
 * 이동 화면의 지역 항목 위젯 베이스 (원작 UIW_ListItem_Location)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Label          : TextBlock, 지역 이름
 *  - Select_Bg_Left : 선택 표시 위젯(원작 UIW_Fx_Btn_Bg_Left). 그 안의 SelectGroupName(Selected_Group)을 선택 중에만,
 *                     HoverWidgetNames(Hover_1, Hover_2)를 마우스를 올린 동안에만 보인다
 *  - Img_MyLocation : 선택한 지역 앞의 표시 (원작 UIT_TeleportLocation_UseLocationIcon, 색은 위젯 BP에서). 선택 중에만 보인다
 *
 * 마우스를 올려도 선택은 바뀌지 않는다 (원작처럼 호버 표시와 선택 표시가 따로다. 선택은 키보드 또는 클릭).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetTravelEntry : public UROPUserWidget,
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
    TObjectPtr<UTextBlock> Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Select_Bg_Left;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_MyLocation;

    /* Select_Bg_Left 위젯 안에서 선택 중에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FName SelectGroupName = TEXT("Selected_Group");

    /* Select_Bg_Left 위젯 안에서 마우스를 올린 동안에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    TArray<FName> HoverWidgetNames = { TEXT("Hover_1"), TEXT("Hover_2") };

    /* 선택 중 / 평소 글자 색 */
    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FLinearColor SelectedLabelColor = FLinearColor(0.94f, 0.94f, 0.94f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Travel")
    FLinearColor NormalLabelColor = FLinearColor(0.533f, 0.533f, 0.533f, 1.f);
};
