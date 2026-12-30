// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelWindow.h"

void UROPViewModelWindow::OpenWindow(FName InWindowName)
{
    UE_MVVM_SET_PROPERTY_VALUE(WindowName, InWindowName);
    SetIsOpen(true);
}

void UROPViewModelWindow::CloseWindow()
{
    OnCloseRequested.Clear();
    
    OnOpenWindowRequested.Clear();

    SetIsOpen(false);
    SetInputSuspended(false);
}

void UROPViewModelWindow::CloseScreen()
{
    CloseWindow();
}

void UROPViewModelWindow::RequestClose()
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    /* 받는 쪽이 창을 닫으며 연결을 비우므로 복사본으로 알린다 */
    const FROPOnWindowCloseRequested Delegate = OnCloseRequested;
    Delegate.Broadcast(this);
}

void UROPViewModelWindow::RequestOpenWindow(FName InWindowName)
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    OnOpenWindowRequested.Broadcast(InWindowName);
}

void UROPViewModelWindow::SetIsOpen(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, bNewValue);
}
