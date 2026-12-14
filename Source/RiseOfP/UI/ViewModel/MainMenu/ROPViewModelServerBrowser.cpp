// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelServerBrowser.h"

void UROPViewModelServerBrowser::OpenBrowser()
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, true);
}

void UROPViewModelServerBrowser::CloseBrowser()
{
    SetInputSuspended(false);
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, false);
}

void UROPViewModelServerBrowser::CloseScreen()
{
    CloseBrowser();
}

void UROPViewModelServerBrowser::SetSessions(const TArray<FROPOnlineSessionEntry>& Sessions)
{
    TArray<TObjectPtr<UROPUIServerItem>> NewItems;
    NewItems.Reserve(Sessions.Num());
    for (const FROPOnlineSessionEntry& Session : Sessions)
    {
        UROPUIServerItem* Item = NewObject<UROPUIServerItem>(this);
        Item->Session = Session;
        NewItems.Add(Item);
    }

    /* 배열은 내용 비교가 의미 없으므로 항상 바꾸고 알린다 */
    Items = MoveTemp(NewItems);
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Items);
}

void UROPViewModelServerBrowser::SetStatusText(const FText& InStatusText)
{
    UE_MVVM_SET_PROPERTY_VALUE(StatusText, InStatusText);
}

void UROPViewModelServerBrowser::RequestJoin(int32 ResultIndex)
{
    if (CanAcceptRequest())
    {
        OnJoinRequested.Broadcast(ResultIndex);
    }
}

void UROPViewModelServerBrowser::RequestRefresh()
{
    if (CanAcceptRequest())
    {
        OnRefreshRequested.Broadcast();
    }
}

void UROPViewModelServerBrowser::RequestQuit()
{
    if (CanAcceptRequest())
    {
        OnQuitRequested.Broadcast();
    }
}
