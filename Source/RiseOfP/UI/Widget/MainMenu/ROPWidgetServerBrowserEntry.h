// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include "ROPWidgetServerBrowserEntry.generated.h"

class UTextBlock;

/**
 * 서버 목록 한 줄 위젯 베이스 (원작 Lobby/UIW_ListItem_TitleScreen을 바탕으로 만든 UIW_ListItem_Server). 항목 데이터는 UROPUIServerItem.
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Label          : TextBlock, 서버 이름
 *  - Text_Players   : TextBlock, 인원 (PlayersFormat, 예 : 1 / 3)
 *  - Select_Bg_Left : 선택 표시 위젯(원작 UIW_Fx_Btn_Bg_Left). 그 안의 SelectGroupName(Selected_Group)을 선택 중에만,
 *                     HoverWidgetNames(Hover_1, Hover_2)를 마우스를 올린 동안에만 보인다
 *
 * 마우스를 올려도 선택은 바뀌지 않는다 (원작처럼 호버 표시와 선택 표시가 따로다. 선택은 키보드 또는 클릭).
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetServerBrowserEntry : public UROPUserWidget,
                                                 public IUserObjectListEntry
{
    GENERATED_BODY()

private:
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
    virtual void NativeOnItemSelectionChanged(bool bIsSelected) override;
    virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
    virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:
    void RefreshSelectionVisual(bool bIsSelected);
    void SetHoverVisible(bool bVisible);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Players;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Select_Bg_Left;

    /* {Current} = 지금 인원, {Max} = 최대 인원 */
    UPROPERTY(EditDefaultsOnly, Category = "ServerBrowser")
    FText PlayersFormat = FText::FromString(TEXT("{Current} / {Max}"));

    /* Select_Bg_Left 위젯 안에서 선택 중에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "ServerBrowser")
    FName SelectGroupName = TEXT("Selected_Group");

    /* Select_Bg_Left 위젯 안에서 마우스를 올린 동안에만 보일 위젯 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "ServerBrowser")
    TArray<FName> HoverWidgetNames = { TEXT("Hover_1"), TEXT("Hover_2") };

    /* 선택 중 / 평소 글자 색 */
    UPROPERTY(EditDefaultsOnly, Category = "ServerBrowser")
    FLinearColor SelectedLabelColor = FLinearColor(0.94f, 0.94f, 0.94f, 1.f);

    UPROPERTY(EditDefaultsOnly, Category = "ServerBrowser")
    FLinearColor NormalLabelColor = FLinearColor(0.533f, 0.533f, 0.533f, 1.f);
};
