// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/ViewModel/ROPViewModelUIScreen.h>
#include "ROPViewModelWindow.generated.h"

/* 창이 닫기를 요청했을 때. 창은 아직 떠 있다 → 받은 쪽(HUD)이 닫는다 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnWindowCloseRequested, class UROPViewModelWindow* /*Window*/);

/* 창이 다른 창을 열어 달라고 요청했을 때 (WindowName = BP_HUD WindowClasses의 이름) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnWindowOpenRequested, FName /*WindowName*/);

/**
 * 전체 화면 창(장비, 인벤토리 등) 하나의 ViewModel. 창을 열 때마다 HUD가 하나씩 만든다 (전역 컬렉션에 등록하지 않는다).
 *
 * 채우는 쪽 : AROPHUD::OpenWindow / CloseWindow (창 위젯을 만들 때 이 ViewModel을 넘긴다)
 * 보는 쪽   : 그 창 위젯(UROPWidgetWindow). 닫히면 스스로 뷰포트에서 떨어진다
 * 받는 쪽   : AROPHUD (OnCloseRequested → 닫기)
 *
 *  - bIsOpen    : 창이 떠 있는지
 *  - WindowName : 창 이름 (ESC 메뉴 버튼의 WidgetName. 예 : Equipment)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelWindow : public UROPViewModelUIScreen
{
    GENERATED_BODY()

public:
    void OpenWindow(FName InWindowName);

    /* 닫는다 (연결은 HUD가 창마다 걸므로 여기서 비운다) */
    void CloseWindow();

    /* UROPViewModelUIScreen : HUD가 화면을 닫을 때 부른다 (= CloseWindow) */
    virtual void CloseScreen() override;

    /* 창 위젯이 닫기 키를 알린다 (닫혀 있거나 입력이 멈춘 동안은 무시) */
    UFUNCTION(BlueprintCallable, Category = "Window")
    void RequestClose();
    
    /* 이 창 위에 다른 창을 열어 달라고 요청한다 (닫혀 있거나 입력이 멈춘 동안은 무시) */
    void RequestOpenWindow(FName InWindowName);

    bool GetIsOpen() const { return bIsOpen; }
    FName GetWindowName() const { return WindowName; }

public:
    FROPOnWindowCloseRequested OnCloseRequested;
    FROPOnWindowOpenRequested OnOpenWindowRequested;

private:
    void SetIsOpen(bool bNewValue);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetWindowName, meta = (AllowPrivateAccess = "true"))
    FName WindowName;
};
