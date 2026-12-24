// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetItemAcquiredEntry.generated.h"

class UImage;
class UTextBlock;
class UROPWidgetItemAcquiredEntry;
struct FROPAcquiredItemInfo;

/* 표시가 끝났을 때 */
DECLARE_DELEGATE_OneParam(FROPOnAcquiredEntryFinished, UROPWidgetItemAcquiredEntry* /* Entry */);

/**
 * 아이템 획득 팝업 한 줄 (원작 Alert/UIW_Alert_GetItem)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetItemAcquiredEntry : public UROPUserWidget
{
    GENERATED_BODY()

public:
    /* 내용을 채우고 처음부터 표시한다 */
    void SetItem(const FROPAcquiredItemInfo& Info);

    FROPOnAcquiredEntryFinished OnFinished;

protected:
    virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
    void UpdateTransition();

protected:
    UPROPERTY(meta = (BindWidget))
    TObjectPtr<UTextBlock> Text_ItemLabel_1;

    /* 수량. 1개면 숨긴다 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Count;

    /* 일반 아이템 아이콘 */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Item;

    /* 무기 아이콘 (세로로 긴 이미지) */
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Heroic;

    /* 나타날 때의 시작 위치 */
    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired")
    FVector2D ShowOffset = FVector2D(-40.0, 0.0);

    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired", meta = (ClampMin = "0.01"))
    float ShowTime = 0.25f;

    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired", meta = (ClampMin = "0.0"))
    float HoldTime = 2.5f;

    UPROPERTY(EditDefaultsOnly, Category = "ItemAcquired", meta = (ClampMin = "0.01"))
    float HideTime = 0.4f;

private:
    float Elapsed = 0.f;
    bool bFinished = true;
};