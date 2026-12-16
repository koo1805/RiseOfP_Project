// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include "ROPUIStructs.generated.h"

class UTexture2D;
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

/**
 * 전체 화면 창(UROPWidgetWindow)의 탭 하나 (예 : 장비 창의 "장비" / "사용 아이템").
 * 탭을 고르면 그 탭의 패널만 보이고 나머지 탭 패널은 숨는다. 창 위젯 BP의 기본값(Tabs)에서 정한다.
 */
USTRUCT(BlueprintType)
struct FROPWindowTab
{
    GENERATED_BODY()

    /* 이 탭을 고르면 보일 패널 위젯 이름 (창 위젯 BP 안의 위젯 이름, 예 : Equip_Group) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window")
    FName PanelName;

    /* 탭에 보이는 문구 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window")
    FText Label;
    
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Window")
    TSoftObjectPtr<UTexture2D> Icon;
};
