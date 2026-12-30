// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetSettingRow.generated.h"

class UButton;
class UTextBlock;
class UWidgetAnimation;
class UROPWidgetSettingRow;

DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnSettingRowEvent, UROPWidgetSettingRow* /*Row*/);

/**
 * 설정 창의 한 줄 (원작 Setting/UIW_Setting_Menu)
 * 왼쪽에 이름, 오른쪽에 조절 장치(BP의 Component 슬롯에 끼우는 슬라이더·켜기/끄기 등)가 온다.
 * 누르면 끝나는 항목(타이틀 화면, 게임 종료)은 Component를 비워 두고 OnClicked만 쓴다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetSettingRow : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativePreConstruct() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
public:
    /* 선택 표시를 켜고 끈다 */
    void SetRowSelected(bool bSelected);

private:
    UFUNCTION()
    void HandleButtonClicked();

    UFUNCTION()
    void HandleButtonHovered();

    void RefreshVisual();
#pragma endregion

public:
    /* 줄을 눌렀을 때 */
    FROPOnSettingRowEvent OnClicked;

    /* 마우스를 올렸을 때 (창이 선택을 옮긴다) */
    FROPOnSettingRowEvent OnHovered;

#pragma region [Member Variables]
protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> Btn;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Label;

    /* 선택 중에만 보이는 배경 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Group_Hovered;

    UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
    TObjectPtr<UWidgetAnimation> Ani_Hover;

    /* 왼쪽에 보이는 이름 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Setting")
    FText LabelText;

    UPROPERTY(EditDefaultsOnly, Category = "Setting")
    FLinearColor NormalColor = FLinearColor(0.533277f, 0.533277f, 0.533277f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "Setting")
    FLinearColor SelectedColor = FLinearColor(0.871367f, 0.048172f, 0.046665f, 1.f);

private:
    bool bRowSelected = false;
#pragma endregion
};
