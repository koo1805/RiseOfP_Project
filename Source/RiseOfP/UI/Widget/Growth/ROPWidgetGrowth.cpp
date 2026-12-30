// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGrowth.h"
#include "ROPWidgetGrowthParts.h"
#include <Components/PanelWidget.h>
#include <Components/TextBlock.h>
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>

namespace ROPGrowthWidget
{
    static void SetShown(UWidget* Widget, bool bShown)
    {
        if (Widget)
        {
            Widget->SetVisibility(bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
        }
    }

    static void SetNumber(UTextBlock* Text, int64 Value)
    {
        if (Text)
        {
            Text->SetText(FText::AsNumber(Value));
        }
    }
}

void UROPWidgetGrowth::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (int32 Index = 0; ; ++Index)
    {
        UROPWidgetGrowthStat* StatWidget = Cast<UROPWidgetGrowthStat>(GetWidgetFromName(*FString::Printf(TEXT("%s%d"), *StatWidgetPrefix, Index)));
        if (!StatWidget)
        {
            break;
        }

        StatWidget->SetIndex(Index);
        StatWidget->OnPartClicked.AddUObject(this, &ThisClass::HandleStatClicked);
        StatWidget->OnStepRequested.AddUObject(this, &ThisClass::HandleStepRequested);
        StatWidgets.Add(StatWidget);
    }

    if (Btn_Upgrade)
    {
        Btn_Upgrade->OnPartClicked.AddUObject(this, &ThisClass::HandleUpgradeClicked);
    }

    if (Btn_Select)
    {
        Btn_Select->SetKeyButton(TEXT("SpaceBar"), NSLOCTEXT("ROPGrowth", "Select", "선택"));
        Btn_Select->OnClicked.AddUObject(this, &ThisClass::HandleSelectPressed);
    }
    if (Btn_Decrease)
    {
        Btn_Decrease->SetKeyButton(TEXT("A"), NSLOCTEXT("ROPGrowth", "Decrease", "내리기"));
        Btn_Decrease->OnClicked.AddUObject(this, &ThisClass::HandleDecreasePressed);
    }
    if (Btn_Increase)
    {
        Btn_Increase->SetKeyButton(TEXT("D"), NSLOCTEXT("ROPGrowth", "Increase", "올리기"));
        Btn_Increase->OnClicked.AddUObject(this, &ThisClass::HandleIncreasePressed);
    }
    if (Btn_Back)
    {
        Btn_Back->SetKeyButton(TEXT("Esc"), NSLOCTEXT("ROPGrowth", "Back", "뒤로"));
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::RequestClose);
    }
}

void UROPWidgetGrowth::NativeConstruct()
{
    Super::NativeConstruct();

    BindGrowthViewModel();
    SelectIndex(0);
}

void UROPWidgetGrowth::NativeDestruct()
{
    UnbindGrowthViewModel();

    Super::NativeDestruct();
}

FReply UROPWidgetGrowth::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    /* 이동과 올리기·내리기는 누르고 있으면 반복한다 */
    if (Key == EKeys::Up || Key == EKeys::W)
    {
        SelectIndex(SelectedIndex - 1);
        return FReply::Handled();
    }
    if (Key == EKeys::Down || Key == EKeys::S)
    {
        SelectIndex(SelectedIndex + 1);
        return FReply::Handled();
    }
    if (Key == EKeys::Left || Key == EKeys::A)
    {
        HandleStepRequested(SelectedIndex, -1);
        return FReply::Handled();
    }
    if (Key == EKeys::Right || Key == EKeys::D)
    {
        HandleStepRequested(SelectedIndex, 1);
        return FReply::Handled();
    }

    if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
    {
        /* 메뉴에서 누른 키가 이어진 반복 입력으로는 확정하지 않는다 */
        if (!InKeyEvent.IsRepeat())
        {
            HandleSelectPressed();
        }
        return FReply::Handled();
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

#pragma region [ViewModel]
void UROPWidgetGrowth::BindGrowthViewModel()
{
    UnbindGrowthViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelGrowth::StaticClass();
        Context.ContextName = GrowthViewModelName;
        GrowthViewModel = Cast<UROPViewModelGrowth>(Collection->FindViewModelInstance(Context));
    }

    if (!GrowthViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Growth viewmodel [%s] not found. Widget[%s] shows nothing."), *GrowthViewModelName.ToString(), *GetName());
        return;
    }

    /* 편집을 시작하며 모든 값을 채운 뒤 연결하고, 지금 값으로 한 번 맞춘다 */
    GrowthViewModel->BeginEdit();

    using FDescriptor = UROPViewModelGrowth::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleGrowthFieldChanged);
    GrowthViewModel->AddFieldValueChangedDelegate(FDescriptor::Stats, Delegate);
    GrowthViewModel->AddFieldValueChangedDelegate(FDescriptor::PreviewRows, Delegate);
    GrowthViewModel->AddFieldValueChangedDelegate(FDescriptor::WeaponPreviewRows, Delegate);
    GrowthViewModel->AddFieldValueChangedDelegate(FDescriptor::Summary, Delegate);
    GrowthViewModel->AddFieldValueChangedDelegate(FDescriptor::Notice, Delegate);

    RefreshStats();
    RefreshPreviewPanel(Box_Preview, nullptr, GrowthViewModel->GetPreviewRows());
    RefreshPreviewPanel(Box_WeaponPreview, Group_Weapon_Attribute, GrowthViewModel->GetWeaponPreviewRows());
    RefreshSummary();
    RefreshNotice();
}

void UROPWidgetGrowth::UnbindGrowthViewModel()
{
    if (GrowthViewModel)
    {
        GrowthViewModel->RemoveAllFieldValueChangedDelegates(this);
        GrowthViewModel->EndEdit();
        GrowthViewModel = nullptr;
    }
}

void UROPWidgetGrowth::HandleGrowthFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelGrowth::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::Stats)
    {
        RefreshStats();
    }
    else if (FieldId == FDescriptor::PreviewRows)
    {
        RefreshPreviewPanel(Box_Preview, nullptr, GrowthViewModel->GetPreviewRows());
    }
    else if (FieldId == FDescriptor::WeaponPreviewRows)
    {
        RefreshPreviewPanel(Box_WeaponPreview, Group_Weapon_Attribute, GrowthViewModel->GetWeaponPreviewRows());
    }
    else if (FieldId == FDescriptor::Summary)
    {
        RefreshSummary();
    }
    else if (FieldId == FDescriptor::Notice)
    {
        RefreshNotice();
    }
}
#pragma endregion

#pragma region [Refresh]
void UROPWidgetGrowth::RefreshStats()
{
    const TArray<FROPGrowthStatView>& Stats = GrowthViewModel->GetStats();
    for (int32 Index = 0; Index < StatWidgets.Num(); ++Index)
    {
        const bool bUsed = Stats.IsValidIndex(Index);
        ROPGrowthWidget::SetShown(StatWidgets[Index], bUsed);
        if (bUsed)
        {
            StatWidgets[Index]->SetData(Stats[Index]);
        }
    }

    /* 줄 수가 달라졌으면 선택 표시를 다시 맞춘다 */
    SelectIndex(SelectedIndex);
}

void UROPWidgetGrowth::RefreshSummary()
{
    const FROPGrowthSummary& Summary = GrowthViewModel->GetSummary();
    const bool bHasPlan = Summary.HasPlan();
    const bool bHasCost = Summary.RequiredErgo >= 0;
    const bool bEnough = bHasCost && Summary.RequiredErgo <= Summary.OwnedErgo;

    ROPGrowthWidget::SetNumber(Text_Value_Level, Summary.Level);
    ROPGrowthWidget::SetNumber(Text_Value_PlannedLevel, Summary.PlannedLevel);
    ROPGrowthWidget::SetShown(Group_PlannedLevel, bHasPlan);

    if (Text_Require_Value)
    {
        Text_Require_Value->SetText(bHasCost ? FText::AsNumber(Summary.RequiredErgo) : FText::FromString(TEXT("-")));
        Text_Require_Value->SetColorAndOpacity(FSlateColor(!bHasCost || bEnough ? NormalErgoColor : NotEnoughErgoColor));
    }

    ROPGrowthWidget::SetNumber(Text_CurrentErgo_Value, Summary.OwnedErgo);
    ROPGrowthWidget::SetNumber(Text_RemainErgo_Value, Summary.OwnedErgo - Summary.RequiredErgo);
    ROPGrowthWidget::SetShown(Img_Arrow, bHasPlan && bEnough);
    ROPGrowthWidget::SetShown(Text_RemainErgo_Value, bHasPlan && bEnough);

    ROPGrowthWidget::SetNumber(Text_Value_LevelupPossible, Summary.AffordableLevels);
    ROPGrowthWidget::SetShown(Group_LevelupPositive, Summary.AffordableLevels > 0);

    if (Btn_Upgrade)
    {
        FText Label = NSLOCTEXT("ROPGrowth", "Upgrade", "레벨 업");
        if (Summary.ConfirmState == EROPGrowthConfirmState::Waiting)
        {
            Label = NSLOCTEXT("ROPGrowth", "Waiting", "처리 중");
        }
        else if (Summary.ConfirmState == EROPGrowthConfirmState::NotEnoughErgo)
        {
            Label = NSLOCTEXT("ROPGrowth", "NotEnoughErgo", "에르고 부족");
        }

        Btn_Upgrade->SetLabel(Label);
        Btn_Upgrade->SetIsEnabled(Summary.ConfirmState == EROPGrowthConfirmState::Ready);
    }
}

void UROPWidgetGrowth::RefreshNotice()
{
    if (!Text_Notice)
    {
        return;
    }

    FText Message;
    switch (GrowthViewModel->GetNotice())
    {
    case EROPGrowthNotice::Rejected:
        Message = NSLOCTEXT("ROPGrowth", "Rejected", "레벨 업하지 못했습니다. 에르고와 레벨을 확인해 주세요.");
        break;
    case EROPGrowthNotice::Timeout:
        Message = NSLOCTEXT("ROPGrowth", "Timeout", "서버 응답이 없습니다. 잠시 뒤 다시 시도해 주세요.");
        break;
    case EROPGrowthNotice::LevelChanged:
        Message = NSLOCTEXT("ROPGrowth", "LevelChanged", "레벨이 바뀌어 선택한 항목을 초기화했습니다.");
        break;
    default:
        break;
    }

    Text_Notice->SetText(Message);
    ROPGrowthWidget::SetShown(Text_Notice, !Message.IsEmpty());
}

void UROPWidgetGrowth::RefreshPreviewPanel(UPanelWidget* Panel, UWidget* Group, const TArray<FROPGrowthPreviewRow>& Rows)
{
    ROPGrowthWidget::SetShown(Group, Rows.Num() > 0);

    if (!Panel || !PreviewRowClass)
    {
        return;
    }

    while (Panel->GetChildrenCount() < Rows.Num())
    {
        Panel->AddChild(CreateWidget<UROPWidgetGrowthPreviewRow>(this, PreviewRowClass));
    }

    for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
    {
        UROPWidgetGrowthPreviewRow* RowWidget = Cast<UROPWidgetGrowthPreviewRow>(Panel->GetChildAt(Index));
        const bool bUsed = RowWidget && Rows.IsValidIndex(Index);
        ROPGrowthWidget::SetShown(Panel->GetChildAt(Index), bUsed);
        if (bUsed)
        {
            RowWidget->SetData(Rows[Index]);
        }
    }
}
#pragma endregion

#pragma region [Input]
int32 UROPWidgetGrowth::GetButtonIndex() const
{
    return GrowthViewModel ? FMath::Min(StatWidgets.Num(), GrowthViewModel->GetStats().Num()) : 0;
}

void UROPWidgetGrowth::SelectIndex(int32 NewIndex)
{
    /* 끝에서 반대쪽 끝으로 돈다 (마지막 = 레벨 업 버튼) */
    const int32 ButtonIndex = GetButtonIndex();
    const int32 Count = ButtonIndex + 1;
    SelectedIndex = ((NewIndex % Count) + Count) % Count;

    for (int32 Index = 0; Index < StatWidgets.Num(); ++Index)
    {
        StatWidgets[Index]->SetSelected(Index == SelectedIndex);
    }
    if (Btn_Upgrade)
    {
        Btn_Upgrade->SetSelected(SelectedIndex == ButtonIndex);
    }
}

void UROPWidgetGrowth::HandleStatClicked(int32 Index)
{
    SelectIndex(Index);
}

void UROPWidgetGrowth::HandleStepRequested(int32 Index, int32 Delta)
{
    if (!GrowthViewModel || !GrowthViewModel->GetStats().IsValidIndex(Index))
    {
        return;
    }

    SelectIndex(Index);

    /* 편집하면 Stats가 다시 만들어지므로 태그를 복사해 넘긴다 */
    const FGameplayTag StatTag = GrowthViewModel->GetStats()[Index].StatTag;
    GrowthViewModel->StepStat(StatTag, Delta);
}

void UROPWidgetGrowth::HandleSelectPressed()
{
    if (SelectedIndex == GetButtonIndex())
    {
        HandleUpgradeClicked(SelectedIndex);
    }
    else
    {
        SelectIndex(GetButtonIndex());
    }
}

void UROPWidgetGrowth::HandleDecreasePressed()
{
    HandleStepRequested(SelectedIndex, -1);
}

void UROPWidgetGrowth::HandleIncreasePressed()
{
    HandleStepRequested(SelectedIndex, 1);
}

void UROPWidgetGrowth::HandleUpgradeClicked(int32 Index)
{
    if (GrowthViewModel)
    {
        SelectIndex(GetButtonIndex());
        GrowthViewModel->Confirm();
    }
}
#pragma endregion