// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelTravel.h"

void UROPViewModelTravel::OpenScreen(const TArray<FROPTravelChapter>& InChapters)
{
    Chapters.Reset();
    for (const FROPTravelChapter& Chapter : InChapters)
    {
        UROPUITravelChapterItem* ChapterItem = NewObject<UROPUITravelChapterItem>(this);
        ChapterItem->Chapter = Chapter;
        Chapters.Add(ChapterItem);
    }
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Chapters);

    /* 항상 첫 챕터부터 보인다 */
    SetSelectedChapterIndex(0);
    RebuildItems();

    /* 내용을 모두 채운 뒤에 연다 (위젯은 열릴 때 내용을 읽어 첫 지역을 선택한다) */
    SetIsOpen(true);
}

void UROPViewModelTravel::CloseScreen()
{
    OnDestinationSelected.Clear();
    OnCloseRequested.Clear();

    SetIsOpen(false);
    SetInputSuspended(false);
}

void UROPViewModelTravel::SelectChapter(int32 ChapterIndex)
{
    if (!bIsOpen || GetInputSuspended() || !Chapters.IsValidIndex(ChapterIndex) || ChapterIndex == SelectedChapterIndex)
    {
        return;
    }

    SetSelectedChapterIndex(ChapterIndex);
    RebuildItems();
}

void UROPViewModelTravel::MoveChapter(int32 Delta)
{
    const int32 ChapterCount = Chapters.Num();
    if (ChapterCount <= 1)
    {
        return;
    }

    /* 끝을 넘어가면 반대쪽 끝으로 돌아온다 (마지막에서 +1 → 처음, 처음에서 -1 → 마지막).
       C++의 %는 음수에서 음수를 돌려주므로(-1 % 3 == -1) 챕터 수를 한 번 더한 뒤 다시 나머지를 구해 0 이상으로 만든다 */
    const int32 Remainder = (SelectedChapterIndex + Delta) % ChapterCount;
    const int32 NewIndex = (Remainder + ChapterCount) % ChapterCount;

    SelectChapter(NewIndex);
}

void UROPViewModelTravel::SelectDestination(FROPTravelDestinationId DestinationId)
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    /* 받는 쪽에서 화면을 닫으며 연결을 비우므로 복사본으로 알린다 */
    const FROPOnTravelDestinationSelected Delegate = OnDestinationSelected;
    Delegate.Broadcast(DestinationId);
}

void UROPViewModelTravel::RequestClose()
{
    if (!bIsOpen || GetInputSuspended())
    {
        return;
    }

    const FROPOnTravelCloseRequested Delegate = OnCloseRequested;
    Delegate.Broadcast();
}

void UROPViewModelTravel::SetIsOpen(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsOpen, bNewValue);
}

void UROPViewModelTravel::SetSelectedChapterIndex(int32 NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(SelectedChapterIndex, NewValue);
}

void UROPViewModelTravel::RebuildItems()
{
    Items.Reset();

    if (Chapters.IsValidIndex(SelectedChapterIndex) && Chapters[SelectedChapterIndex])
    {
        const FROPTravelChapter& Chapter = Chapters[SelectedChapterIndex]->Chapter;
        for (const FROPTravelDestination& Destination : Chapter.Destinations)
        {
            UROPUITravelItem* Item = NewObject<UROPUITravelItem>(this);
            Item->DestinationId = FROPTravelDestinationId(Chapter.ChapterId, Destination.LocationId);
            Item->Destination = Destination;
            Items.Add(Item);
        }
    }

    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Items);
}
