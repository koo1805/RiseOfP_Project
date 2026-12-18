// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include <Blueprint/IUserObjectListEntry.h>
#include "ROPWidgetStatRow.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;

/* 능력치 한 줄 (원작 UIW_ListItem_Stat_Normal) */
USTRUCT(BlueprintType)
struct FROPStatRowData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
    FText Label;

    /* 값. 최대 3개, 오른쪽부터 채우고 사이에 '/' 구분선을 그린다 (예 : 210 / 210) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
    TArray<FText> Values;

    /* 이름 앞 아이콘 (페이블 아츠 종류 등). 비우면 숨긴다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
    TSoftObjectPtr<UTexture2D> Icon;

    /* 페이블 아츠 소모 칸 수 (0이면 숨긴다) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat", meta = (ClampMin = "0"))
    int32 FableCost = 0;

    bool IsEmpty() const { return Label.IsEmpty() && Values.IsEmpty() && FableCost <= 0; }
};

/* 짧은 능력치 칸 (원작 UIW_ListItem_Stat_Simple. 공격 유형, 공격 능력 등급) */
USTRUCT(BlueprintType)
struct FROPStatSimpleData
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
    FText Label;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
    FText Value;

    /* 값 대신 보일 공격 유형 그림 (Img_Motion). 비우면 Text_Value를 보인다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
    TSoftObjectPtr<UTexture2D> MotionIcon;

    bool HasMotionIcon() const { return !MotionIcon.IsNull(); }
    bool IsEmpty() const { return Label.IsEmpty() && Value.IsEmpty() && !HasMotionIcon(); }
};

/* ListView 항목으로 넘기는 능력치 줄 */
UCLASS()
class RISEOFP_API UROPUIStatRowItem : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(Transient)
    FROPStatRowData Data;
};

/**
 * 능력치 한 줄 위젯 베이스 (원작 Common/UIW_ListItem_Stat_Normal). 직접 놓아도, ListView 칸으로 써도 된다
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Img_Icon, Text_Label
 *  - Stat_1~3 (값 상자) / Text_Value_1~3, Stat_Slash_01 / Stat_Slash_02 (구분선)
 *  - Stat_Fable / FableUnit_0~5 : 페이블 아츠 소모 칸
 *  - Element, Diff : 원작의 속성·비교 표시. 쓰지 않으므로 숨긴다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetStatRow : public UROPUserWidget, public IUserObjectListEntry
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;
    virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;

public:
    void SetData(const FROPStatRowData& InData);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Icon;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Stat_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Stat_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Stat_3;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_1;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_2;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value_3;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Stat_Slash_01;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Stat_Slash_02;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Stat_Fable;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Element;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Diff;

    /* 소모 칸 위젯 이름 앞부분 (뒤에 0부터 번호) */
    UPROPERTY(EditDefaultsOnly, Category = "Stat")
    FString FableUnitPrefix = TEXT("FableUnit_");

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UWidget>> FableUnits;
};

/**
 * 짧은 능력치 칸 위젯 베이스 (원작 Common/UIW_ListItem_Stat_Simple)
 *
 * 위젯 BP 구성 : Text_Label, Text_Value, Img_Motion (공격 유형 그림), Img_Icon·Diff (숨긴다)
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetStatSimple : public UROPUserWidget
{
    GENERATED_BODY()

protected:
    virtual void NativeOnInitialized() override;

public:
    void SetData(const FROPStatSimpleData& InData);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Label;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Value;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UImage> Img_Motion;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Img_Icon;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UWidget> Diff;
};