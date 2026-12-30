// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetContextMenu.h"
#include <Components/CanvasPanelSlot.h>
#include <Components/VerticalBox.h>
#include <UI/Widget/Common/ROPWidgetContextMenuEntry.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPWidgetContextMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    SetVisibility(ESlateVisibility::Collapsed);
}

void UROPWidgetContextMenu::OpenMenu(const TArray<FText>& Labels, const FVector2D& Position, const FVector2D& AreaSize)
{
    if (!EntryClass)
    {
        UE_LOG(LogROPGame, Warning, TEXT("ContextMenu[%s] EntryClass is not set"), *GetName());
        return;
    }
    if (Labels.IsEmpty())
    {
        return;
    }

    ListBox->ClearChildren();
    Entries.Reset();

    for (const FText& EntryLabel : Labels)
    {
        UROPWidgetContextMenuEntry* Entry = CreateWidget<UROPWidgetContextMenuEntry>(this, EntryClass);
        if (!Entry)
        {
            continue;
        }

        const int32 Index = Entries.Add(Entry);
        Entry->SetLabel(EntryLabel);
        Entry->OnEntryClicked.AddUObject(this, &ThisClass::ConfirmEntry, Index);
        Entry->OnEntryHovered.AddUObject(this, &ThisClass::SelectEntry, Index);
        ListBox->AddChildToVerticalBox(Entry);
    }

    /* 메뉴 바깥 클릭도 받아야 하므로 Visible */
    SetVisibility(ESlateVisibility::Visible);
    bMenuOpen = true;
    SelectEntry(0);

    /* 화면 밖으로 나가지 않게 안쪽으로 당긴다 */
    if (UCanvasPanelSlot* MenuSlot = Cast<UCanvasPanelSlot>(Menu->Slot))
    {
        Menu->ForceLayoutPrepass();
        const FVector2D MenuSize = Menu->GetDesiredSize();
        MenuSlot->SetPosition(FVector2D(
            FMath::Clamp(Position.X, 0.0, FMath::Max(0.0, AreaSize.X - MenuSize.X)),
            FMath::Clamp(Position.Y, 0.0, FMath::Max(0.0, AreaSize.Y - MenuSize.Y))));
    }
}

void UROPWidgetContextMenu::CloseMenu()
{
    if (!bMenuOpen)
    {
        return;
    }

    /* 항목은 다음에 열 때 비운다 (항목 클릭 처리 도중에 닫힐 수 있다) */
    bMenuOpen = false;
    SelectedIndex = INDEX_NONE;
    SetVisibility(ESlateVisibility::Collapsed);
}

void UROPWidgetContextMenu::HandleMenuKey(const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 이동은 누르고 있으면 반복한다 */
    if (Key == EKeys::W || Key == EKeys::Up)
    {
        SelectEntry(SelectedIndex - 1);
        return;
    }
    if (Key == EKeys::S || Key == EKeys::Down)
    {
        SelectEntry(SelectedIndex + 1);
        return;
    }

    /* 메뉴를 연 Space를 누르고 있어도 바로 실행되지 않게 한다 */
    if (InKeyEvent.IsRepeat())
    {
        return;
    }

    if (Key == EKeys::SpaceBar || Key == EKeys::Enter)
    {
        ConfirmEntry(SelectedIndex);
    }
    else if (Key == EKeys::Escape || Key == EKeys::BackSpace)
    {
        CloseMenu();
    }
}

FReply UROPWidgetContextMenu::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    /* 메뉴 상자 안의 빈 곳은 무시하고, 바깥을 누르면 닫는다 */
    if (!Menu->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition()))
    {
        CloseMenu();
    }

    return FReply::Handled();
}

void UROPWidgetContextMenu::SelectEntry(int32 Index)
{
    if (Entries.IsEmpty())
    {
        return;
    }

    /* 끝에서 멈춘다 (원작과 같다) */
    SelectedIndex = FMath::Clamp(Index, 0, Entries.Num() - 1);
    for (int32 EntryIndex = 0; EntryIndex < Entries.Num(); ++EntryIndex)
    {
        Entries[EntryIndex]->SetEntrySelected(EntryIndex == SelectedIndex);
    }
}

void UROPWidgetContextMenu::ConfirmEntry(int32 Index)
{
    if (!bMenuOpen || !Entries.IsValidIndex(Index))
    {
        return;
    }

    CloseMenu();
    OnConfirmed.Broadcast(Index);
}