// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/ViewModel/ROPViewModelUIScreen.h>
#include "ROPViewModelGameMenu.generated.h"

/* 메뉴 버튼을 골랐을 때 (WindowName = 버튼에 적힌 열 창 이름. 예 : Equipment, Inventory). 메뉴는 아직 떠 있다 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnGameMenuWindowRequested, FName /*WindowName*/);

/* 닫기 키를 눌렀을 때. 메뉴는 아직 떠 있다 → 받은 쪽(HUD)이 닫는다 */
DECLARE_MULTICAST_DELEGATE(FROPOnGameMenuCloseRequested);

/**
 * ESC 메뉴(원작 UIW_HUD_Menu : 장비 / 인벤토리 / 캐릭터 정보 / 설정 버튼 + 벨트·파우치) ViewModel
 *
 * 채우는 쪽 : AROPHUD::OpenGameMenu / CloseGameMenu (ESC 입력 = AROPPlayerController가 HUD에 요청)
 * 보는 쪽   : ESC 메뉴 위젯(UROPWidgetGameMenu)
 * 받는 쪽   : AROPHUD (OnCloseRequested → 닫기, OnWindowRequested → 창 열기)
 *
 *  - bIsOpen : 메뉴가 떠 있는지
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelGameMenu : public UROPViewModelUIScreen
{
    GENERATED_BODY()

#pragma region [Open / Close]
public:
    void OpenMenu();

    /* 닫는다. 연결(OnWindowRequested / OnCloseRequested)은 HUD가 한 번만 걸어 두므로 비우지 않는다 */
    void CloseMenu();

    /* UROPViewModelUIScreen : HUD가 화면을 닫을 때 부른다 (= CloseMenu) */
    virtual void CloseScreen() override;

    bool GetIsOpen() const { return bIsOpen; }
#pragma endregion

#pragma region [View]
public:
    /* 메뉴 위젯이 버튼 선택을 알린다 (닫혀 있거나 입력이 멈춘 동안은 무시) */
    UFUNCTION(BlueprintCallable, Category = "GameMenu")
    void RequestWindow(FName WindowName);

    /* 메뉴 위젯이 닫기 키를 알린다 (닫혀 있거나 입력이 멈춘 동안은 무시) */
    UFUNCTION(BlueprintCallable, Category = "GameMenu")
    void RequestClose();

    /* 메뉴를 보여 줄 위젯이 있는지 (없으면 열어도 아무것도 뜨지 않는다 → HUD가 열지 않는다) */
    void AddView() { ++ViewCount; }
    void RemoveView() { ViewCount = FMath::Max(0, ViewCount - 1); }
    bool HasView() const { return ViewCount > 0; }
#pragma endregion

public:
    FROPOnGameMenuWindowRequested OnWindowRequested;
    FROPOnGameMenuCloseRequested OnCloseRequested;

private:
    void SetIsOpen(bool bNewValue);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    int32 ViewCount = 0;
};
