// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetLegionArmExchange.h"
#include "ROPWidgetLegionArmFeature.h"
#include <Components/Image.h>
#include <Components/ListView.h>
#include <Components/PanelWidget.h>
#include <Components/TextBlock.h>
#include <Components/TileView.h>
#include <Engine/GameInstance.h>
#include <Engine/Texture2D.h>
#include <Engine/World.h>
#include <GameFramework/PlayerController.h>
#include <TimerManager.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelLegionArmExchange.h>
#include <UI/ViewModel/ROPViewModelInventoryItem.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/Common/ROPWidgetStatRow.h>
#include <UI/Widget/Inventory/ROPWidgetInventoryItemEntry.h>
#include <UI/Widget/Inventory/ROPWidgetItemInfo.h>
#include <GlobalDefines/ROPLogDefines.h>

UROPWidgetLegionArmExchange::UROPWidgetLegionArmExchange(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
}

void UROPWidgetLegionArmExchange::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (const FName& WidgetName : UnusedWidgetNames)
    {
        if (UWidget* Unused = GetWidgetFromName(WidgetName))
        {
            Unused->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    if (Slot_SlaveArm_0)
    {
        Slot_SlaveArm_0->InitAsSlot();
        Slot_SlaveArm_0->SetSlotSelected(true);
        Slot_SlaveArm_0->OnSlotClicked.AddUObject(this, &ThisClass::HandleEquipClicked);
    }

    if (Text_Slot)
    {
        Text_Slot->SetText(NSLOCTEXT("ROPLegionArm", "Slot", "슬롯"));
    }

    if (List_InvenItemLarge)
    {
        List_InvenItemLarge->SetSelectionMode(ESelectionMode::Single);
        List_InvenItemLarge->OnItemClicked().AddUObject(this, &ThisClass::HandleArmClicked);
        List_InvenItemLarge->OnEntryWidgetGenerated().AddUObject(this, &ThisClass::HandleArmEntryGenerated);
    }

    if (Btn_Equip)
    {
        Btn_Equip->OnClicked.AddUObject(this, &ThisClass::HandleEquipClicked);
    }

    if (Btn_Back)
    {
        Btn_Back->SetKeyButton(TEXT("Esc"), NSLOCTEXT("ROPLegionArm", "Back", "뒤로"));
        Btn_Back->OnClicked.AddUObject(this, &ThisClass::HandleBackClicked);
    }
}

void UROPWidgetLegionArmExchange::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetLegionArmExchange::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

FReply UROPWidgetLegionArmExchange::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    const bool bSelecting = ViewModel && ViewModel->GetIsSelecting();

    if (bSelecting)
    {
        int32 Delta = 0;
        if (Key == EKeys::Left || Key == EKeys::A)       { Delta = -1; }
        else if (Key == EKeys::Right || Key == EKeys::D) { Delta = 1; }
        else if (Key == EKeys::Up || Key == EKeys::W)    { Delta = -ColumnCount; }
        else if (Key == EKeys::Down || Key == EKeys::S)  { Delta = ColumnCount; }

        if (Delta != 0)
        {
            MoveSelection(Delta);
            return FReply::Handled();
        }
    }

    /* 누르고 있어서 반복된 입력으로는 고르거나 닫지 않는다 (앞 화면에서 누른 키가 이어지는 경우) */
    if (Key == EKeys::SpaceBar || Key == EKeys::Enter)
    {
        if (!InKeyEvent.IsRepeat())
        {
            HandleEquipClicked();
        }
        return FReply::Handled();
    }

    if (Key == EKeys::Escape || Key == EKeys::BackSpace)
    {
        if (!InKeyEvent.IsRepeat())
        {
            HandleBackClicked();
        }
        return FReply::Handled();
    }

    return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FReply UROPWidgetLegionArmExchange::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (처리하지 않으면 게임 뷰포트가 포커스를 가져가 키 입력을 못 받는다). 끌면 뒤의 캐릭터가 돈다 */
    return BeginCharacterDrag(InMouseEvent);
}

#pragma region [ViewModel]
void UROPWidgetLegionArmExchange::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    if (UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelLegionArmExchange::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelLegionArmExchange>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Legion arm exchange viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ViewModel->AddView();

    using FDescriptor = UROPViewModelLegionArmExchange::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bInputSuspended, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::EquippedArm, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsSelecting, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::Arms, Delegate);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::SelectedArm, Delegate);

    RefreshOpen();
}

void UROPWidgetLegionArmExchange::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetLegionArmExchange::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelLegionArmExchange::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        RefreshOpen();
    }
    else if (FieldId == FDescriptor::bInputSuspended)
    {
        RequestFocus();
    }
    else if (!ViewModel || !ViewModel->GetIsOpen())
    {
        /* 닫혀 있는 동안 바뀐 값은 다음에 열릴 때 한꺼번에 읽는다 */
        return;
    }
    else if (FieldId == FDescriptor::EquippedArm)
    {
        RefreshEquippedArm();
        RefreshEquipButton();
    }
    else if (FieldId == FDescriptor::bIsSelecting)
    {
        RefreshSelecting();
    }
    else if (FieldId == FDescriptor::Arms)
    {
        RefreshArms();
    }
    else if (FieldId == FDescriptor::SelectedArm)
    {
        RefreshSelectedArm();
    }
}

void UROPWidgetLegionArmExchange::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();
    SetVisibility(bIsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    if (bIsOpen)
    {
        RefreshEquippedArm();
        RefreshSelecting();
        RequestFocus();
    }
}

void UROPWidgetLegionArmExchange::RequestFocus()
{
    FocusScreen();
    if (const UWorld* World = GetWorld())
    {
        World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusScreen);
    }
}

void UROPWidgetLegionArmExchange::FocusScreen()
{
    if (!ViewModel || !ViewModel->GetIsOpen() || ViewModel->GetInputSuspended())
    {
        return;
    }

    if (APlayerController* PlayerController = GetOwningPlayer())
    {
        SetUserFocus(PlayerController);
    }
    SetKeyboardFocus();
}
#pragma endregion

#pragma region [Equipped Arm]
void UROPWidgetLegionArmExchange::RefreshEquippedArm()
{
    UROPViewModelInventoryItem* Item = ViewModel ? ViewModel->GetEquippedArm() : nullptr;

    if (Slot_SlaveArm_0)
    {
        Slot_SlaveArm_0->SetSlotItem(Item);
    }

    if (Text_SlaveArm_Name)
    {
        Text_SlaveArm_Name->SetText(Item ? Item->GetItemName() : FText::GetEmpty());
    }

    RefreshAbilities();
    RefreshFeatures();
}

void UROPWidgetLegionArmExchange::RefreshAbilities()
{
    if (!List_Abilities)
    {
        return;
    }

    TArray<UROPUIStatRowItem*> Rows;
    const UROPViewModelInventoryItem* Item = ViewModel ? ViewModel->GetEquippedArm() : nullptr;
    if (const FROPItemProperty_LegionArm* LegionArm = Item ? Item->GetLegionArmInfo() : nullptr)
    {
        UROPUIStatRowItem* AttackRow = NewObject<UROPUIStatRowItem>(this);
        AttackRow->Data.Label = AttackPowerLabel;
        AttackRow->Data.Values.Add(FText::AsNumber(FMath::RoundToInt(LegionArm->AttackPower)));
        Rows.Add(AttackRow);
    }
    List_Abilities->SetListItems(Rows);
}

void UROPWidgetLegionArmExchange::RefreshFeatures()
{
    if (!List_Reinforceinfo)
    {
        return;
    }

    List_Reinforceinfo->ClearChildren();

    const UROPViewModelInventoryItem* Item = ViewModel ? ViewModel->GetEquippedArm() : nullptr;
    if (!Item || !FeatureWidgetClass)
    {
        return;
    }

    /* 첫 줄은 리전 암 자체의 설명 (원작과 같다) */
    TArray<FROPLegionArmFeature> Rows;
    FROPLegionArmFeature& ArmRow = Rows.AddDefaulted_GetRef();
    ArmRow.Name = Item->GetItemName();
    ArmRow.Description = Item->GetItemDescription();
    if (const FROPItemProperty_LegionArm* LegionArm = Item->GetLegionArmInfo())
    {
        Rows.Append(LegionArm->Features);
    }

    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        if (UROPWidgetLegionArmFeature* RowWidget = CreateWidget<UROPWidgetLegionArmFeature>(this, FeatureWidgetClass))
        {
            RowWidget->SetFeature(Rows[Index].Name, Rows[Index].Description, FeatureIcons.IsValidIndex(Index) ? FeatureIcons[Index].Get() : nullptr);
            List_Reinforceinfo->AddChild(RowWidget);
        }
    }
}
#pragma endregion

#pragma region [Select Arm]
void UROPWidgetLegionArmExchange::RefreshSelecting()
{
    const bool bSelecting = ViewModel && ViewModel->GetIsSelecting();

    if (Group_SlaveArmDepth1)
    {
        Group_SlaveArmDepth1->SetVisibility(bSelecting ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
    }
    if (Group_SlaveArmDepth2)
    {
        Group_SlaveArmDepth2->SetVisibility(bSelecting ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }

    RefreshArms();
}

void UROPWidgetLegionArmExchange::RefreshArms()
{
    if (List_InvenItemLarge && ViewModel)
    {
        List_InvenItemLarge->SetListItems(ViewModel->GetArms());
    }

    RefreshSelectedArm();
}

void UROPWidgetLegionArmExchange::RefreshSelectedArm()
{
    UROPViewModelInventoryItem* Item = ViewModel && ViewModel->GetIsSelecting() ? ViewModel->GetSelectedArm() : nullptr;

    if (List_InvenItemLarge)
    {
        if (Item)
        {
            List_InvenItemLarge->SetSelectedItem(Item);
            List_InvenItemLarge->RequestScrollItemIntoView(Item);
        }
        else
        {
            List_InvenItemLarge->ClearSelection();
        }
    }

    if (ItemInfo_Arm)
    {
        ItemInfo_Arm->SetItem(Item, CategoryLabel);
        ItemInfo_Arm->SetVisibility(Item ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
    }

    RefreshEquipButton();
}

void UROPWidgetLegionArmExchange::RefreshEquipButton()
{
    if (!Btn_Equip || !ViewModel)
    {
        return;
    }

    const bool bSelecting = ViewModel->GetIsSelecting();
    Btn_Equip->SetKeyButton(TEXT("SpaceBar"), bSelecting
        ? NSLOCTEXT("ROPLegionArm", "Equip", "장착")
        : NSLOCTEXT("ROPLegionArm", "Change", "변경"));

    const bool bShown = !bSelecting || ViewModel->CanExchange();
    Btn_Equip->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UROPWidgetLegionArmExchange::HandleArmClicked(UObject* Item)
{
    /* 처음 누르면 고르고, 이미 고른 칸을 다시 누르면 장착한다 (장착 중인 팔이면 무시된다) */
    UROPViewModelInventoryItem* Arm = Cast<UROPViewModelInventoryItem>(Item);
    if (ViewModel && Arm)
    {
        if (Arm == ViewModel->GetSelectedArm())
        {
            ViewModel->RequestExchange();
        }
        else
        {
            ViewModel->SelectArm(Arm);
        }
    }

    /* 같은 칸이면 알림이 없으므로 선택 표시를 직접 맞추고, 목록이 가져간 포커스를 되찾는다 */
    RefreshSelectedArm();
    FocusScreen();
}

void UROPWidgetLegionArmExchange::HandleArmEntryGenerated(UUserWidget& EntryWidget)
{
    UImage* MarkImage = Cast<UImage>(EntryWidget.GetWidgetFromName(EquippedMarkImageName));
    if (MarkImage && EquippedMark)
    {
        MarkImage->SetBrushFromTexture(EquippedMark, false);
    }
}

void UROPWidgetLegionArmExchange::MoveSelection(int32 Delta)
{
    const TArray<TObjectPtr<UROPViewModelInventoryItem>>& Arms = ViewModel->GetArms();
    const int32 Index = Arms.IndexOfByKey(ViewModel->GetSelectedArm());
    const int32 NewIndex = Index == INDEX_NONE ? 0 : Index + Delta;
    if (Arms.IsValidIndex(NewIndex))
    {
        ViewModel->SelectArm(Arms[NewIndex]);
    }
}
#pragma endregion

void UROPWidgetLegionArmExchange::HandleEquipClicked()
{
    if (!ViewModel)
    {
        return;
    }

    if (ViewModel->GetIsSelecting())
    {
        ViewModel->RequestExchange();
    }
    else
    {
        ViewModel->BeginSelect();
    }

    FocusScreen();
}

void UROPWidgetLegionArmExchange::HandleBackClicked()
{
    if (ViewModel && ViewModel->GetIsSelecting() && !ViewModel->GetInputSuspended())
    {
        ViewModel->EndSelect();
        FocusScreen();
    }
    else if (ViewModel)
    {
        ViewModel->RequestClose();
    }
}
