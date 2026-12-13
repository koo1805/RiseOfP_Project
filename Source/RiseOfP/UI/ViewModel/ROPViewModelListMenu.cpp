// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelListMenu.h"

void UROPViewModelListMenu::OpenMenu(const FText& InName, const FText& InDescription, const TArray<FROPUIMenuEntry>& InEntries, bool bWithBackdrop)
{
    SetMenuName(InName);
    SetMenuDescription(InDescription);

    Items.Reset();
    for (const FROPUIMenuEntry& Entry : InEntries)
    {
        UROPUIMenuItem* Item = NewObject<UROPUIMenuItem>(this);
        Item->Entry = Entry;
        Items.Add(Item);
    }
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Items);

    /* 암전과 함께 : 배경만 켜고, 화면 페이드 위젯이 암전이 끝났다고 알릴 때까지 기다린다.
       이미 배경이 켜져 있으면(하위 화면에서 돌아옴 등) 다시 암전하지 않으므로 기다릴 것이 없다 */
    const bool bStartBackdrop = bWithBackdrop && !bBackdropActive && HasBackdropView();
    if (bStartBackdrop)
    {
        bWaitingForBackdrop = true;
        SetBackdropActive(true);
        return;
    }

    /* 내용을 모두 채운 뒤에 연다 (위젯은 열릴 때 내용을 읽어 첫 항목을 선택한다) */
    bWaitingForBackdrop = false;
    SetIsOpen(true);
}

void UROPViewModelListMenu::CloseMenu()
{
    OnEntrySelected.Clear();
    OnCloseRequested.Clear();

    bWaitingForBackdrop = false;
    SetIsOpen(false);
    SetBackdropActive(false);
    SetInputSuspended(false);
}

void UROPViewModelListMenu::CloseScreen()
{
    CloseMenu();
}

void UROPViewModelListMenu::SelectEntry(FGameplayTag ActionTag)
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    /* 받는 쪽에서 메뉴를 닫으며 연결을 비우므로 복사본으로 알린다 */
    const FROPOnListMenuEntrySelected Delegate = OnEntrySelected;
    Delegate.Broadcast(ActionTag);
}

void UROPViewModelListMenu::RequestClose()
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    const FROPOnListMenuCloseRequested Delegate = OnCloseRequested;
    Delegate.Broadcast();
}

void UROPViewModelListMenu::NotifyBackdropReady()
{
    if (!bWaitingForBackdrop)
    {
        return;
    }

    bWaitingForBackdrop = false;
    SetIsOpen(true);
}

void UROPViewModelListMenu::SetBackdropActive(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bBackdropActive, bNewValue);
}

void UROPViewModelListMenu::SetIsOpen(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, bNewValue);
}

void UROPViewModelListMenu::SetMenuName(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(MenuName, NewValue);
}

void UROPViewModelListMenu::SetMenuDescription(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(MenuDescription, NewValue);
}
