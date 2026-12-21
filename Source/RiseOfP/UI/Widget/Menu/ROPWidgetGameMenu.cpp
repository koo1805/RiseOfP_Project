// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPWidgetGameMenu.h"
#include <Components/PanelWidget.h>
#include <Components/TextBlock.h>
#include <Engine/GameInstance.h>
#include <Engine/World.h>
#include <Animation/WidgetAnimation.h>
#include <TimerManager.h>
#include <GameFramework/PlayerController.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UObject/UnrealType.h>
#include <UI/ViewModel/ROPViewModelGameMenu.h>
#include <GlobalDefines/ROPLogDefines.h>

#include "GlobalDefines/ROPGameplayTags.h"
#include "UI/ViewModel/ROPViewModelEquipment.h"
#include "UI/Widget/Inventory/ROPWidgetInventoryItemEntry.h"

UROPWidgetGameMenu::UROPWidgetGameMenu(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    /* 키 입력을 직접 받는다 */
    SetIsFocusable(true);
    
    BeltSlotTags.Add(TEXT("Belt1_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_1);
    BeltSlotTags.Add(TEXT("Belt1_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_2);
    BeltSlotTags.Add(TEXT("Belt1_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_UpperSlots_3);
    BeltSlotTags.Add(TEXT("Belt2_0"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_1);
    BeltSlotTags.Add(TEXT("Belt2_1"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_2);
    BeltSlotTags.Add(TEXT("Belt2_2"), ROPGameplayTags::Item_EquipmentSlots_QuickSlots_LowerSlots_3);
}

void UROPWidgetGameMenu::NativeConstruct()
{
    Super::NativeConstruct();

    CollectMenuButtons();
    BindEquipmentViewModel();
    BindViewModel();
}

void UROPWidgetGameMenu::NativeDestruct()
{
    UnbindViewModel();
    UnbindEquipmentViewModel();
    MenuButtons.Reset();

    Super::NativeDestruct();
}

void UROPWidgetGameMenu::NativeOnInitialized()
{
    Super::NativeOnInitialized();
    
    InitBelt();
}

FReply UROPWidgetGameMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
    const FKey Key = InKeyEvent.GetKey();

    if (Key == EKeys::Left || Key == EKeys::A)
    {
        SelectButton(SelectedIndex - 1);
    }
    else if (Key == EKeys::Right || Key == EKeys::D)
    {
        SelectButton(SelectedIndex + 1);
    }
    /* 누르고 있어서 반복된 입력으로는 고르거나 닫지 않는다 (메뉴를 연 ESC가 이어지는 경우) */
    else if (!InKeyEvent.IsRepeat())
    {
        if (Key == EKeys::Enter || Key == EKeys::SpaceBar)
        {
            ActivateSelectedButton();
        }
        else if (Key == EKeys::Escape || Key == EKeys::BackSpace)
        {
            if (ViewModel)
            {
                ViewModel->RequestClose();
            }
        }
    }

    /* 메뉴가 떠 있는 동안 키 입력은 게임으로 넘기지 않는다 */
    return FReply::Handled();
}

FReply UROPWidgetGameMenu::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);

    if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
    {
        const int32 HoveredIndex = FindHoveredButton();
        if (HoveredIndex != INDEX_NONE)
        {
            SelectButton(HoveredIndex);
            ActivateSelectedButton();
        }
    }

    /* 빈 곳을 눌러도 여기서 처리한 것으로 한다 (게임 뷰포트가 포커스를 가져가지 않게) */
    return FReply::Handled();
}

FReply UROPWidgetGameMenu::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
    const int32 HoveredIndex = FindHoveredButton();
    if (HoveredIndex != INDEX_NONE && HoveredIndex != SelectedIndex)
    {
        SelectButton(HoveredIndex);
    }

    return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void UROPWidgetGameMenu::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelGameMenu::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelGameMenu>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("Game menu viewmodel [%s] not found. Widget[%s] stays hidden."), *ViewModelName.ToString(), *GetName());
        SetVisibility(ESlateVisibility::Collapsed);
        return;
    }

    ViewModel->AddView();

    using FDescriptor = UROPViewModelGameMenu::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);
    ViewModel->AddFieldValueChangedDelegate(FDescriptor::bIsOpen, Delegate);
    ViewModel->AddFieldValueChangedDelegate(UROPViewModelUIScreen::FFieldNotificationClassDescriptor::bInputSuspended, Delegate);

    /* 지금 값으로 맞춘다 (평소에는 닫혀 있으므로 숨긴다) */
    RefreshOpen();
}

void UROPWidgetGameMenu::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel->RemoveView();
        ViewModel = nullptr;
    }
}

void UROPWidgetGameMenu::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelGameMenu::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::bIsOpen)
    {
        RefreshOpen();
    }
    /* 위에 창(장비·인벤토리 등)이 뜨면 메뉴는 숨고, 그 창이 닫혀 다시 입력을 받게 되면 보이며 포커스를 되찾는다 */
    else if (ViewModel && ViewModel->GetIsOpen())
    {
        const bool bSuspended = ViewModel->GetInputSuspended();
        SetVisibility(bSuspended ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
        if (!bSuspended)
        {
            FocusMenu();
        }
    }
}

void UROPWidgetGameMenu::RefreshOpen()
{
    const bool bIsOpen = ViewModel && ViewModel->GetIsOpen();

    SetVisibility(bIsOpen ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

    if (bIsOpen)
    {
        /* 열 때마다 첫 버튼부터 */
        SelectButton(0);

        if (Ani_Visible)
        {
            PlayAnimation(Ani_Visible, 0.f, 1, EUMGSequencePlayMode::Forward, 1.f);
        }

        /* 방금 Collapsed에서 풀린 위젯은 이번 프레임에 포커스를 못 받는 경우가 있어 다음 틱에 한 번 더 요청한다 */
        FocusMenu();
        if (const UWorld* World = GetWorld())
        {
            World->GetTimerManager().SetTimerForNextTick(this, &ThisClass::FocusMenu);
        }
    }
    else if (Ani_Visible)
    {
        StopAnimation(Ani_Visible);
    }

    OnMenuOpenChanged(bIsOpen);
}

void UROPWidgetGameMenu::CollectMenuButtons()
{
    MenuButtons.Reset();

    if (!Group_Menu)
    {
        return;
    }

    for (int32 ChildIndex = 0; ChildIndex < Group_Menu->GetChildrenCount(); ++ChildIndex)
    {
        if (UUserWidget* Button = Cast<UUserWidget>(Group_Menu->GetChildAt(ChildIndex)))
        {
            MenuButtons.Add(Button);
        }
    }
}

void UROPWidgetGameMenu::SelectButton(int32 Index)
{
    if (MenuButtons.Num() == 0)
    {
        SelectedIndex = INDEX_NONE;
        return;
    }

    SelectedIndex = FMath::Clamp(Index, 0, MenuButtons.Num() - 1);

    for (int32 ButtonIndex = 0; ButtonIndex < MenuButtons.Num(); ++ButtonIndex)
    {
        UUserWidget* Button = MenuButtons[ButtonIndex];
        UWidget* SelectedImage = (Button && !SelectedImageName.IsNone()) ? Button->GetWidgetFromName(SelectedImageName) : nullptr;
        if (SelectedImage)
        {
            SelectedImage->SetVisibility(ButtonIndex == SelectedIndex ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
        }
    }

    const UUserWidget* Selected = MenuButtons[SelectedIndex];
    if (Text_Title)
    {
        Text_Title->SetText(GetButtonText(Selected, ButtonTitleProperty));
    }
    if (Text_Desc)
    {
        Text_Desc->SetText(GetButtonText(Selected, ButtonDescProperty));
    }
}

void UROPWidgetGameMenu::ActivateSelectedButton()
{
    if (!ViewModel || !MenuButtons.IsValidIndex(SelectedIndex))
    {
        return;
    }

    ViewModel->RequestWindow(GetButtonName(MenuButtons[SelectedIndex]));
}

int32 UROPWidgetGameMenu::FindHoveredButton() const
{
    for (int32 ButtonIndex = 0; ButtonIndex < MenuButtons.Num(); ++ButtonIndex)
    {
        if (MenuButtons[ButtonIndex] && MenuButtons[ButtonIndex]->IsHovered())
        {
            return ButtonIndex;
        }
    }
    return INDEX_NONE;
}

FName UROPWidgetGameMenu::GetButtonName(const UUserWidget* Button) const
{
    const FNameProperty* Property = Button ? FindFProperty<FNameProperty>(Button->GetClass(), ButtonWindowNameProperty) : nullptr;
    return Property ? Property->GetPropertyValue_InContainer(Button) : NAME_None;
}

FText UROPWidgetGameMenu::GetButtonText(const UUserWidget* Button, FName PropertyName) const
{
    const FTextProperty* Property = (Button && !PropertyName.IsNone()) ? FindFProperty<FTextProperty>(Button->GetClass(), PropertyName) : nullptr;
    return Property ? Property->GetPropertyValue_InContainer(Button) : FText::GetEmpty();
}

void UROPWidgetGameMenu::FocusMenu()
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

void UROPWidgetGameMenu::InitBelt()
{
    /* 미사용하는 벨트 슬롯은 숨김 처리한다 -> 현재는 하드 코딩 */
    for (const FName& WidgetName : UnusedBeltNames)
    {
        if (UWidget* Widget = GetWidgetFromName(WidgetName))
        {
            Widget->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    for (const TPair<FName, FGameplayTag>& Pair : BeltSlotTags)
    {
        /* 각 슬롯에 태그 유효성 검사 */
        UROPWidgetInventoryItemEntry* SlotWidget = Cast<UROPWidgetInventoryItemEntry>(GetWidgetFromName(Pair.Key));
        if (!SlotWidget || !Pair.Value.IsValid())
        {
            UE_LOG(LogROPGame, Warning, TEXT("Game menu[%s] belt widget [%s] not found or has no slot tag"), *GetName(), *Pair.Key.ToString());
            continue;
        }

        /* 슬롯 모드 : 장착 표시(Img_Equip)를 숨긴다 */
        SlotWidget->InitAsSlot();
        SlotWidget->SetSlotSelected(false);
        BeltWidgets.Add(Pair.Value, SlotWidget);
    }
    
    /* 벨트 부분의 SubTitle 텍스트 지정 */
    const TPair<FName, FText> SubTitles[] =
    {
        { TEXT("SubTitle_Belt_1"), NSLOCTEXT("ROPGameMenu", "BeltRow1", "상단 벨트") },
        { TEXT("SubTitle_Belt_2"), NSLOCTEXT("ROPGameMenu", "BeltRow2", "하단 벨트") },
    };
    for (const TPair<FName, FText>& Pair : SubTitles)
    {
        const UUserWidget* SubTitle = Cast<UUserWidget>(GetWidgetFromName(Pair.Key));
        if (UTextBlock* Text = SubTitle ? Cast<UTextBlock>(SubTitle->GetWidgetFromName(TEXT("Text_Title"))) : nullptr)
        {
            Text->SetText(Pair.Value);
        }
    }
}

void UROPWidgetGameMenu::BindEquipmentViewModel()
{
    UnbindEquipmentViewModel();

    /* 슬롯에 해당하는 장착품 뷰모델 가져오기 */
    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelEquipment::StaticClass();
        Context.ContextName = EquipmentViewModelName;
        EquipmentViewModel = Cast<UROPViewModelEquipment>(Collection->FindViewModelInstance(Context));
    }

    /* 바인딩 진행, FieldId인 Slots 값이 변화하면 바인딩한 함수 호출 */
    if (EquipmentViewModel)
    {
        EquipmentViewModel->AddFieldValueChangedDelegate(
            UROPViewModelEquipment::FFieldNotificationClassDescriptor::Slots,
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleEquipmentFieldChanged));
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("Equipment viewmodel [%s] not found. Game menu[%s] belt shows nothing."), *EquipmentViewModelName.ToString(), *GetName());
    }

    RefreshBelt();
}

void UROPWidgetGameMenu::UnbindEquipmentViewModel()
{
    if (EquipmentViewModel)
    {
        EquipmentViewModel->RemoveAllFieldValueChangedDelegates(this);
        EquipmentViewModel = nullptr;
    }
}

void UROPWidgetGameMenu::HandleEquipmentFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    RefreshBelt();
}

void UROPWidgetGameMenu::RefreshBelt()
{
    for (const TPair<FGameplayTag, TObjectPtr<UROPWidgetInventoryItemEntry>>& Pair : BeltWidgets)
    {
        const bool bHasSlot = EquipmentViewModel && EquipmentViewModel->HasSlot(Pair.Key);

        /* 표시 전용이라 마우스를 받지 않는다 */
        Pair.Value->SetVisibility(bHasSlot ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
        Pair.Value->SetSlotItem(bHasSlot ? EquipmentViewModel->GetSlotItem(Pair.Key) : nullptr);
    }
}
