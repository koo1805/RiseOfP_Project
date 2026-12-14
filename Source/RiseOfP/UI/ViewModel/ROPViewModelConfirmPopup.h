// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <UI/ViewModel/ROPViewModelUIScreen.h>
#include <UI/Defines/ROPUIEnums.h>
#include "ROPViewModelConfirmPopup.generated.h"

/* 확인 / 취소를 골랐을 때. 팝업은 아직 떠 있다 → 받은 쪽이 닫는다 */
DECLARE_MULTICAST_DELEGATE(FROPOnConfirmPopupAnswered);

/**
 * 확인 팝업 ViewModel (제목 + 안내 문구 + 확인 / 취소. 원작 UIW_Popup에 제목·안내 모듈을 넣은 모습)
 *
 * 채우는 쪽 : AROPHUD::OpenConfirmPopup / CloseConfirmPopup (팝업을 띄우려는 쪽은 HUD에 요청한다)
 * 보는 쪽   : 확인 팝업 위젯(UROPWidgetConfirmPopup)
 * 받는 쪽   : 팝업을 띄운 쪽(예 : UROPGA_UseStargazer)이 OnConfirmed / OnCanceled에 연결한다
 *
 *  - bIsOpen : 팝업이 떠 있는지
 *  - Title   : 제목 (예 : 이동)
 *  - Message : 안내 문구 (예 : 겨울숲의 오두막 / 해당 장소로 이동하시겠습니까?)
 *  - Buttons : 보일 버튼 (확인·취소 / 확인만 / 없음 = 처리 중 안내)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPViewModelConfirmPopup : public UROPViewModelUIScreen
{
    GENERATED_BODY()

#pragma region [Open / Close]
public:
    /* 내용을 채우고 연다. 띄운 쪽의 연결은 건드리지 않는다 (ClosePopup에서 비운다) */
    void OpenPopup(const FText& InTitle, const FText& InMessage, EROPPopupButtons InButtons = EROPPopupButtons::ConfirmCancel);

    /* 닫는다. 띄운 쪽의 연결(OnConfirmed / OnCanceled)을 비운다 */
    void ClosePopup();

    /* UROPViewModelUIScreen : HUD가 화면을 닫을 때 부른다 (= ClosePopup) */
    virtual void CloseScreen() override;

    bool GetIsOpen() const { return bIsOpen; }
    const FText& GetTitle() const { return Title; }
    const FText& GetMessage() const { return Message; }
    EROPPopupButtons GetButtons() const { return Buttons; }
#pragma endregion

#pragma region [View]
public:
    /* 팝업 위젯이 확인을 알린다 (닫혀 있으면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Popup")
    void Confirm();

    /* 팝업 위젯이 취소를 알린다 (닫혀 있으면 무시) */
    UFUNCTION(BlueprintCallable, Category = "Popup")
    void Cancel();

    /* 팝업을 보여 줄 위젯이 있는지 (없으면 열어도 아무것도 뜨지 않는다 → HUD가 열지 않는다) */
    void AddView() { ++ViewCount; }
    void RemoveView() { ViewCount = FMath::Max(0, ViewCount - 1); }
    bool HasView() const { return ViewCount > 0; }
#pragma endregion

public:
    /* 팝업을 띄운 쪽이 연결한다. ClosePopup에서 비워진다 */
    FROPOnConfirmPopupAnswered OnConfirmed;
    FROPOnConfirmPopupAnswered OnCanceled;

private:
    void SetIsOpen(bool bNewValue);

private:
    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetIsOpen, meta = (AllowPrivateAccess = "true"))
    bool bIsOpen = false;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetTitle, meta = (AllowPrivateAccess = "true"))
    FText Title;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetMessage, meta = (AllowPrivateAccess = "true"))
    FText Message;

    UPROPERTY(BlueprintReadOnly, FieldNotify, Getter = GetButtons, meta = (AllowPrivateAccess = "true"))
    EROPPopupButtons Buttons = EROPPopupButtons::ConfirmCancel;

    int32 ViewCount = 0;
};
