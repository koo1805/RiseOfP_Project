// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <UI/ViewModel/ROPViewModelGrowth.h>
#include "ROPWidgetGrowthParts.generated.h"

class UButton;
class UImage;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnGrowthPartClicked, int32 /*Index*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnGrowthStatStep, int32 /*Index*/, int32 /*Delta*/);

/**
 * 강화 창에서 키보드로 고를 수 있는 칸의 공통 부모 (스탯 줄, 강화 버튼)
 *
 * 위젯 BP 구성 (없어도 동작)
 *  - Btn       : Button, 칸 전체 클릭 (IsFocusable은 꺼 둔다)
 *  - FX_Select : 원작 UIW_Fx_Listbar. 안의 Img_Select는 선택 중에만, Group_Hover는 마우스를 올린 동안에만 보인다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGrowthSelectable : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

public:
    void SetIndex(int32 InIndex) { Index = InIndex; }
    void SetSelected(bool bSelected);

    FROPOnGrowthPartClicked OnPartClicked;

private:
    UFUNCTION()
    void HandleClicked();

    void SetFxVisible(const FName& WidgetName, bool bVisible);

protected:
    int32 Index = INDEX_NONE;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> Btn;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> FX_Select;

    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FName SelectImageName = TEXT("Img_Select");

    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FName HoverGroupName = TEXT("Group_Hover");
};

/**
 * 스탯 한 줄 (원작 UIW_CharacterUpgrade_Stat). 원작 UIW_Spinner 대신 버튼 두 개와 숫자를 쓴다
 *  - Img_Icon, Text_Label, Text_Value
 *  - Btn_Down / Btn_Up : Button (IsFocusable은 꺼 둔다)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGrowthStat : public UROPWidgetGrowthSelectable
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;

public:
    void SetData(const FROPGrowthStatView& InData);

    FROPOnGrowthStatStep OnStepRequested;

private:
    UFUNCTION()
    void HandleDownClicked();

    UFUNCTION()
    void HandleUpClicked();

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Icon;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> Btn_Down;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> Btn_Up;

    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FLinearColor NormalColor = FLinearColor(FColor(193, 193, 193));

    /* 올린 스탯의 숫자 색 (원작 CL_Positive) */
    UPROPERTY(EditDefaultsOnly, Category = "Growth")
    FLinearColor RaisedColor = FLinearColor(FColor(32, 164, 169));
};

/* 강화 버튼 (원작 UIW_CharacterUpgrade_Button) : Text_Upgrade */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGrowthButton : public UROPWidgetGrowthSelectable
{
    GENERATED_BODY()

public:
    void SetLabel(const FText& InLabel);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Upgrade;
};

/* 능력치 미리보기 한 줄 : 이름, 현재값 → 예상값. 바뀌지 않으면 화살표와 예상값을 숨긴다 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetGrowthPreviewRow : public UROPUserWidget
{
    GENERATED_BODY()

public:
    void SetData(const FROPGrowthPreviewRow& InData);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Current;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Arrow;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Expected;
};