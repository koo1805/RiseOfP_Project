// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include "ROPUIStructs.generated.h"

/**
 * 목록형 메뉴의 항목 하나 (예 : 별바라기 메뉴의 "다른 지역으로 이동한다").
 * 별바라기·NPC 등 메뉴를 가진 쪽이 항목 배열로 갖고, 메뉴 위젯이 목록으로 보여 준다.
 */
USTRUCT(BlueprintType)
struct FROPUIMenuEntry
{
    GENERATED_BODY()

    /* 이 항목을 골랐을 때 전달되는 태그 (UI.Menu.<메뉴 종류>.<항목>, 예 : UI.Menu.Stargazer.Travel) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu", meta = (Categories = "UI.Menu"))
    FGameplayTag ActionTag;

    /* 메뉴에 보이는 문구 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Menu")
    FText Label;
};
