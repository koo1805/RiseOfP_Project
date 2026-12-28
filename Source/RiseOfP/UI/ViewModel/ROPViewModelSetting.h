// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <MVVMViewModelBase.h>
#include "ROPViewModelSetting.generated.h"

/* 설정 창의 항목을 눌렀을 때. 창은 아직 떠 있다 → 받은 쪽(HUD)이 확인을 받고 실행한다 */
DECLARE_MULTICAST_DELEGATE(FROPOnSettingRequested);

/**
 * 설정 창(원작 Setting/UIW_Setting) 내용의 ViewModel. 창을 열고 닫는 것은 UROPViewModelWindow가 맡는다.
 *
 * 보는 쪽 : 설정 창 위젯(UROPWidgetSetting)
 * 받는 쪽 : AROPHUD (타이틀로 나가기, 게임 종료)
 *
 * 값이 있는 설정(소리 크기, 마우스 감도 등)은 여기에 FieldNotify 속성으로 추가한다.
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelSetting : public UMVVMViewModelBase
{
    GENERATED_BODY()

public:
    /* 위젯이 "타이틀 화면" 선택을 알린다 */
    UFUNCTION(BlueprintCallable, Category = "Setting")
    void RequestReturnToTitle();

    /* 위젯이 "게임 종료" 선택을 알린다 */
    UFUNCTION(BlueprintCallable, Category = "Setting")
    void RequestQuitGame();

public:
    /* HUD가 살아 있는 동안 한 번만 연결한다 */
    FROPOnSettingRequested OnReturnToTitleRequested;
    FROPOnSettingRequested OnQuitGameRequested;
};
