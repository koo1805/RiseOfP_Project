// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include "ROPWidgetTabEntry.generated.h"

class UTextBlock;

/**
 * 글자 탭 목록의 항목 데이터 (탭 문구 + 순번). 창 위젯(UROPWidgetWindow)이 탭 목록에 넣는다.
 */
UCLASS()
class RISEOFP_API UROPUITabItem : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(BlueprintReadOnly, Category = "Tab")
    FText Label;

    UPROPERTY(BlueprintReadOnly, Category = "Tab")
    int32 TabIndex = INDEX_NONE;
};

/**
 * 글자 탭 위젯 베이스 (원작 Common/UIW_ListItem_Tab : 장비 창 위쪽의 "장비 / 사용 아이템 / 코스튬")
 *
 * 탭 목록(ListView)의 항목. 항목 데이터 = UROPUITabItem. 선택은 목록의 선택 상태를 그대로 따른다.
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Label      : TextBlock, 탭 문구 (선택 중 SelectedLabelColor, 평소 NormalLabelColor)
 *  - SelectedBG : 문구 뒤 표시 위젯(원작 UIW_Fx_Btn_Bg). 그 안의 SelectedGroupName(Selected_Group)을 선택 중에만,
 *                 HoverWidgetNames(Hover_1, Hover_2)를 마우스를 올린 동안에만 보인다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetTabEntry : public UROPUserWidget,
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
    UFUNCTION(BlueprintImplementableEvent, Category = "Tab")
    void OnSelectionVisualChanged(bool bIsSelected);

private:
    void RefreshSelectionVisual(bool bIsSelected);
    void SetHoverVisible(bool bVisible);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> SelectedBG;

    UPROPERTY(EditDefaultsOnly, Category = "Tab")
    FName SelectedGroupName = TEXT("Selected_Group");

    UPROPERTY(EditDefaultsOnly, Category = "Tab")
    TArray<FName> HoverWidgetNames = { TEXT("Hover_1"), TEXT("Hover_2") };

    /* 선택 중 / 평소 문구 색 (원작 : 선택 밑줄의 붉은색 / 위젯의 기본 회색) */
    UPROPERTY(EditDefaultsOnly, Category = "Tab")
    FLinearColor SelectedLabelColor = FLinearColor(0.791298f, 0.039546f, 0.039546f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Tab")
    FLinearColor NormalLabelColor = FLinearColor(0.533277f, 0.533277f, 0.533277f, 1.f);
};
