// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetKeyButton.generated.h"

class UButton;
class UImage;
class UTextBlock;
class UDataTable;

DECLARE_MULTICAST_DELEGATE(FROPOnKeyButtonClicked);

/**
 * 키 안내 버튼 위젯 베이스 (원작 UIW_Btn_Key : 화면 아래의 "[SPACE] 이동  [ESC] 닫기" 같은 안내 하나)
 *
 * 키 그림과 문구를 보여 주고, 마우스로 누르면 OnClicked로 알린다 (키 입력 자체는 이 버튼이 아니라 화면 위젯이 받는다).
 * 무엇을 보여 줄지는 배치한 인스턴스에서 정한다 (KeyImageRowName, LabelText → 디자이너에서도 바로 보인다).
 *  - 키 그림 : KeyImageTable(원작 UIDT_TextImage, 행 구조 RichImageRow)에서 KeyImageRowName 행의 브러시 (예 : SpaceBar, Esc, E)
 *  - 문구가 비어 있으면 키 그림만 보인다
 *  - 둘 다 지정하지 않은 인스턴스는 건드리지 않는다 (위젯 BP에 배치한 모습 그대로)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Btn        : Button, 클릭을 받는다 (포커스를 가져가지 않게 IsFocusable은 꺼 둔다)
 *  - Icon       : Image, 키 그림
 *  - TextGroup  : 문구를 감싼 위젯 (문구가 있을 때만 보인다)
 *  - Text_Label : TextBlock, 문구
 *  - SelectedBG : 문구 뒤 표시 위젯(원작 UIW_Fx_Btn_Bg). 그 안의 HoverWidgetNames(Hover_1, Hover_2)를 마우스를 올린 동안에만 보인다
 *                 (문구 영역 안에 있어서 키 그림만 있는 버튼에는 호버 표시가 없다 = 원작 구성 그대로)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetKeyButton : public UROPUserWidget
{
    GENERATED_BODY()

private:
    virtual void NativePreConstruct() override;
    virtual void NativeConstruct() override;
    virtual void NativeDestruct() override;

#pragma region [Member Functions]
public:
    /* 키 그림과 문구를 바꾼다 */
    UFUNCTION(BlueprintCallable, Category = "KeyButton")
    void SetKeyButton(FName InKeyImageRowName, const FText& InLabelText);

    /* "누르고 있기" 표시(키 둘레 테두리 + 위쪽 화살표)를 켜고 끈다 (원작 SetHoldControlGuide) */
    void SetHoldGuide(bool bHold);

private:
    /* KeyImageRowName / LabelText를 위젯에 넣는다 */
    void RefreshKeyButton();

    UFUNCTION()
    void HandleButtonClicked();

    UFUNCTION()
    void HandleButtonHovered();

    UFUNCTION()
    void HandleButtonUnhovered();

    void SetHoverVisible(bool bVisible);
#pragma endregion

public:
    /* 마우스로 눌렀을 때 */
    FROPOnKeyButtonClicked OnClicked;

#pragma region [Member Variables]
protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UButton> Btn;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Icon;

    /* 누르고 있기 표시 : 묶음, 그 안의 테두리, 키 위 화살표 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> HoldGroup;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> QuadrangleBG;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Arrow;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> TextGroup;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> SelectedBG;

    /* SelectedBG 위젯 안에서 마우스를 올린 동안에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "KeyButton")
    TArray<FName> HoverWidgetNames = { TEXT("Hover_1"), TEXT("Hover_2") };

    /* 키 그림 표 (원작 UIDT_TextImage. 행 이름 = 키, 행 구조 = RichImageRow) */
    UPROPERTY(EditDefaultsOnly, Category = "KeyButton", meta = (RequiredAssetDataTags = "RowStructure=/Script/UMG.RichImageRow"))
    TObjectPtr<UDataTable> KeyImageTable;

    /* 보여 줄 키 그림의 행 이름 (예 : SpaceBar, Esc, E). 비어 있거나 표에 없으면 키 그림을 숨긴다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KeyButton")
    FName KeyImageRowName;

    /* 키 그림 옆 문구 (예 : 이동, 닫기). 비어 있으면 문구를 숨긴다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "KeyButton")
    FText LabelText;
#pragma endregion
};
