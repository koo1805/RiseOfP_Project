// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelGameMenu.h"

void UROPViewModelGameMenu::OpenMenu()
{
    SetIsOpen(true);
}

void UROPViewModelGameMenu::CloseMenu()
{
    SetIsOpen(false);
    SetInputSuspended(false);
}

void UROPViewModelGameMenu::CloseScreen()
{
    CloseMenu();
}

void UROPViewModelGameMenu::RequestWindow(FName WindowName)
{
    if (!bIsOpen || GetInputSuspended() || WindowName.IsNone())
    {
        return;
    }

    OnWindowRequested.Broadcast(WindowName);
}

void UROPViewModelGameMenu::RequestClose()
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    /* 받는 쪽이 메뉴를 닫으며 상태가 바뀌므로 복사본으로 알린다 */
    const FROPOnGameMenuCloseRequested Delegate = OnCloseRequested;
    Delegate.Broadcast();
}

void UROPViewModelGameMenu::SetIsOpen(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, bNewValue);
}
