// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetServerBrowserEntry.h"
#include <Components/TextBlock.h>
#include <UI/ViewModel/MainMenu/ROPViewModelServerBrowser.h>

void UROPWidgetServerBrowserEntry::NativeOnListItemObjectSet(UObject* ListItemObject)
{
    IUserObjectListEntry::NativeOnListItemObjectSet(ListItemObject);

    if (const UROPUIServerItem* Item = Cast<UROPUIServerItem>(ListItemObject))
    {
        const FROPOnlineSessionEntry& Session = Item->Session;

        if (Label)
        {
            Label->SetText(FText::FromString(Session.ServerName));
        }

        if (Text_Players)
        {
            FFormatNamedArguments Args;
            Args.Add(TEXT("Current"), Session.PlayerCount);
            Args.Add(TEXT("Max"), Session.MaxPlayers);
            Text_Players->SetText(FText::Format(PlayersFormat, Args));
        }
    }

    /* 항목 위젯은 재사용되므로 지금 상태로 다시 맞춘다 */
    SetHoverVisible(IsHovered());
    RefreshSelectionVisual(IsListItemSelected());
}

void UROPWidgetServerBrowserEntry::NativeOnItemSelectionChanged(bool bIsSelected)
{
    IUserObjectListEntry::NativeOnItemSelectionChanged(bIsSelected);

    RefreshSelectionVisual(bIsSelected);
}

void UROPWidgetServerBrowserEntry::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseEnter(InGeometry, InMouseEvent);

    SetHoverVisible(true);
}

void UROPWidgetServerBrowserEntry::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseLeave(InMouseEvent);

    SetHoverVisible(false);
}

void UROPWidgetServerBrowserEntry::SetHoverVisible(bool bVisible)
{
    if (!Select_Bg_Left)
    {
        return;
    }

    for (const FName& HoverWidgetName : HoverWidgetNames)
    {
        if (UWidget* HoverWidget = Select_Bg_Left->GetWidgetFromName(HoverWidgetName))
        {
            HoverWidget->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }
}

void UROPWidgetServerBrowserEntry::RefreshSelectionVisual(bool bIsSelected)
{
    if (Select_Bg_Left && !SelectGroupName.IsNone())
    {
        if (UWidget* SelectGroup = Select_Bg_Left->GetWidgetFromName(SelectGroupName))
        {
            SelectGroup->SetVisibility(bIsSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        }
    }

    if (Label)
    {
        Label->SetColorAndOpacity(FSlateColor(bIsSelected ? SelectedLabelColor : NormalLabelColor));
    }
}
