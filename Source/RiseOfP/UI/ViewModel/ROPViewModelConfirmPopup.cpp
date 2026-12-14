// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelConfirmPopup.h"

void UROPViewModelConfirmPopup::OpenPopup(const FText& InTitle, const FText& InMessage, EROPPopupButtons InButtons)
{
    UE_MVVM_SET_PROPERTY_VALUE(Buttons, InButtons);
    UE_MVVM_SET_PROPERTY_VALUE(Title, InTitle);
    UE_MVVM_SET_PROPERTY_VALUE(Message, InMessage);

    /* 내용을 모두 채운 뒤에 연다 (위젯은 열릴 때 내용을 읽는다) */
    SetIsOpen(true);
}

void UROPViewModelConfirmPopup::ClosePopup()
{
    OnConfirmed.Clear();
    OnCanceled.Clear();

    SetIsOpen(false);
    SetInputSuspended(false);
}

void UROPViewModelConfirmPopup::CloseScreen()
{
    ClosePopup();
}

void UROPViewModelConfirmPopup::Confirm()
{
    if (!bIsOpen || GetInputSuspended() || Buttons == EROPPopupButtons::None)
    {
        return;
    }

    /* 받는 쪽에서 팝업을 닫으며 연결을 비우므로 복사본으로 알린다 */
    const FROPOnConfirmPopupAnswered Delegate = OnConfirmed;
    Delegate.Broadcast();
}

void UROPViewModelConfirmPopup::Cancel()
{
    if (!bIsOpen || GetInputSuspended() || Buttons == EROPPopupButtons::None)
    {
        return;
    }

    /* 확인만 있는 팝업(알림)은 닫기 키도 확인으로 처리한다 */
    const FROPOnConfirmPopupAnswered Delegate = (Buttons == EROPPopupButtons::ConfirmOnly) ? OnConfirmed : OnCanceled;
    Delegate.Broadcast();
}

void UROPViewModelConfirmPopup::SetIsOpen(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, bNewValue);
}
