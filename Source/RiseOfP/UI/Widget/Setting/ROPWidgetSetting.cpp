// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetSetting.h"
#include <Blueprint/WidgetTree.h>
#include <Components/PanelWidget.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <UI/ViewModel/ROPViewModelSetting.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/Setting/ROPWidgetSettingRow.h>

void UROPWidgetSetting::NativeConstruct()
{
    /* Super가 첫 탭을 고른다 */
    Super::NativeConstruct();

    FindSettingViewModel();

    if (Btn_Back)
    {
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::HandleBackClicked);
    }

    /* 탭이 하나뿐이면 탭 이동 키 안내를 숨긴다 */
    const ESlateVisibility TabKeyVisibility = GetTabCount() > 1 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
    if (Btn_Tab_LeftKey)
    {
        Btn_Tab_LeftKey->SetVisibility(TabKeyVisibility);
    }
    if (Btn_Tab_RightKey)
    {
        Btn_Tab_RightKey->SetVisibility(TabKeyVisibility);
    }

    RefreshRows();
}

void UROPWidgetSetting::NativeDestruct()
{
    UnbindRows();
    SettingViewModel = nullptr;

    if (Btn_Back)
    {
        Btn_Back->OnClicked.RemoveAll(this);
    }

    Super::NativeDestruct();
}

FReply UROPWidgetSetting::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    if (Key == EKeys::Up || Key == EKeys::W)
    {
        SelectRow(SelectedRowIndex - 1);
        return FReply::Handled();
    }
    if (Key == EKeys::Down || Key == EKeys::S)
    {
        SelectRow(SelectedRowIndex + 1);
        return FReply::Handled();
    }

    /* 누르고 있어서 반복된 입력으로는 고르지 않는다 (아래 화면에서 누른 키가 이어지는 경우) */
    if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
    {
        if (!InKeyEvent.IsRepeat() && Rows.IsValidIndex(SelectedRowIndex))
        {
            HandleRowClicked(Rows[SelectedRowIndex]);
        }
        return FReply::Handled();
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UROPWidgetSetting::NativeOnTabRequested(int32 TabIndex)
{
    Super::NativeOnTabRequested(TabIndex);

    RefreshRows();
}

#pragma region [Rows]
void UROPWidgetSetting::FindSettingViewModel()
{
    const UGameInstance* GameInstance = GetGameInstance();
    const UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    if (const UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelSetting::StaticClass();
        Context.ContextName = SettingViewModelName;
        SettingViewModel = Cast<UROPViewModelSetting>(Collection->FindViewModelInstance(Context));
    }

    if (!SettingViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Setting viewmodel [%s] not found. Widget[%s] rows do nothing."), *SettingViewModelName.ToString(), *GetName());
    }
}

void UROPWidgetSetting::RefreshRows()
{
    UnbindRows();

    const FName PanelName = Tabs.IsValidIndex(GetSelectedTab()) ? Tabs[GetSelectedTab()].PanelName : NAME_None;
    UWidget* Panel = PanelName.IsNone() ? nullptr : GetWidgetFromName(PanelName);
    if (!Panel)
    {
        return;
    }

    UWidgetTree::ForWidgetAndChildren(Panel, [this](UWidget* Widget)
        {
            UROPWidgetSettingRow* Row = Cast<UROPWidgetSettingRow>(Widget);
            if (Row && Row->GetVisibility() != ESlateVisibility::Collapsed)
            {
                Row->SetRowSelected(false);
                Row->OnHovered.AddUObject(this, &ThisClass::HandleRowHovered);
                Row->OnClicked.AddUObject(this, &ThisClass::HandleRowClicked);
                Rows.Add(Row);
            }
        });

    SelectRow(0);
}

void UROPWidgetSetting::UnbindRows()
{
    for (UROPWidgetSettingRow* Row : Rows)
    {
        if (Row)
        {
            Row->OnHovered.RemoveAll(this);
            Row->OnClicked.RemoveAll(this);
        }
    }

    Rows.Reset();
    SelectedRowIndex = INDEX_NONE;
}

void UROPWidgetSetting::SelectRow(int32 Index)
{
    const int32 RowCount = Rows.Num();
    if (RowCount == 0)
    {
        return;
    }

    SelectedRowIndex = ((Index % RowCount) + RowCount) % RowCount;
    for (int32 RowIndex = 0; RowIndex < RowCount; ++RowIndex)
    {
        if (Rows[RowIndex])
        {
            Rows[RowIndex]->SetRowSelected(RowIndex == SelectedRowIndex);
        }
    }
}

void UROPWidgetSetting::HandleRowHovered(UROPWidgetSettingRow* Row)
{
    const int32 RowIndex = Rows.IndexOfByKey(Row);
    if (RowIndex != INDEX_NONE)
    {
        SelectRow(RowIndex);
    }
}

void UROPWidgetSetting::HandleRowClicked(UROPWidgetSettingRow* Row)
{
    if (!Row || !SettingViewModel)
    {
        return;
    }

    if (Row == Exit_1)
    {
        SettingViewModel->RequestReturnToTitle();
    }
    else if (Row == Exit_2)
    {
        SettingViewModel->RequestQuitGame();
    }
}

void UROPWidgetSetting::HandleBackClicked()
{
    RequestClose();
}
#pragma endregion
