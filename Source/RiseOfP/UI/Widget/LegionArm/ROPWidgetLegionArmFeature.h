// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/Widget/ROPUserWidget.h>
#include "ROPWidgetLegionArmFeature.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UUserWidget;

/**
 * 리전 암 기능 설명 한 줄 (원작 UIW_SlaveArm_List : 아이콘 + 이름 + 설명)
 *
 * 위젯 BP 구성 (이름이 같아야 연결된다, 없어도 동작)
 *  - Text_Title / Text_Info : 이름 / 설명
 *  - Icon_Reinforce         : 아이콘 위젯 (원작 UIW_SlaveArm_ReinforceSlot). 그 안의 IconImageName Image에 그림을 넣는다
 */
UCLASS(Abstract)
class RISEOFP_API UROPWidgetLegionArmFeature : public UROPUserWidget
{
    GENERATED_BODY()

public:
    void SetFeature(const FText& InName, const FText& InDescription, UTexture2D* InIcon);

protected:
    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Title;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UTextBlock> Text_Info;

    UPROPERTY(meta = (BindWidgetOptional))
    TObjectPtr<UUserWidget> Icon_Reinforce;

    /* 아이콘 위젯 안에서 그림을 넣을 Image 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "LegionArm")
    FName IconImageName = TEXT("Icon");
};
