#include "ROPWidgetQuickSlot.h"
#include <Engine/GameInstance.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <UI/ViewModel/ROPViewModelQuickSlot.h>
#include <UI/ViewModel/ROPViewModelQuickSlotBeltGroup.h>
#include <UI/Widget/QuickSlot/ROPWidgetQuickSlotItem.h>
#include <GlobalDefines/ROPLogDefines.h>

void UROPWidgetQuickSlot::NativeOnInitialized()
{
    Super::NativeOnInitialized();

    for (const FName& PartName : UnusedWidgetNames)
    {
        if (UWidget* Part = GetWidgetFromName(PartName))
        {
            Part->SetVisibility(ESlateVisibility::Collapsed);
        }
    }

    CollectSlots(UpperSlotNames, UpperSlots);
    CollectSlots(LowerSlotNames, LowerSlots);

    /* 작은 사각형은 수량을 숨긴다 */
    for (const TArray<TObjectPtr<UROPWidgetQuickSlotItem>>* Slots : { &UpperSlots, &LowerSlots })
    {
        for (int32 Index = 1; Index < Slots->Num(); ++Index)
        {
            if ((*Slots)[Index])
            {
                (*Slots)[Index]->SetQuantityShown(false);
            }
        }
    }
}

void UROPWidgetQuickSlot::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetQuickSlot::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

void UROPWidgetQuickSlot::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelQuickSlot::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelQuickSlot>(Collection->FindViewModelInstance(Context));
    }

    if (!ViewModel)
    {
        UE_LOG(LogROPGame, Warning, TEXT("QuickSlot viewmodel [%s] not found. Widget[%s] shows nothing."), *ViewModelName.ToString(), *GetName());
        RefreshBelt(nullptr, UpperSlots);
        RefreshBelt(nullptr, LowerSlots);
        RefreshUseButtons();
        return;
    }

    using FDescriptor = UROPViewModelQuickSlotBeltGroup::FFieldNotificationClassDescriptor;
    const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
        INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleBeltFieldChanged);

    for (UROPViewModelQuickSlotBeltGroup* BeltGroup : { ViewModel->GetUpperBelts(), ViewModel->GetLowerBelts() })
    {
        if (BeltGroup)
        {
            BeltGroup->AddFieldValueChangedDelegate(FDescriptor::bIsSelected, Delegate);
            BeltGroup->AddFieldValueChangedDelegate(FDescriptor::MainItem, Delegate);
            BeltGroup->AddFieldValueChangedDelegate(FDescriptor::PreviewItems, Delegate);
        }
    }

    RefreshBelt(ViewModel->GetUpperBelts(), UpperSlots);
    RefreshBelt(ViewModel->GetLowerBelts(), LowerSlots);
    RefreshUseButtons();
}

void UROPWidgetQuickSlot::UnbindViewModel()
{
    if (ViewModel)
    {
        for (UROPViewModelQuickSlotBeltGroup* Belt : { ViewModel->GetUpperBelts(), ViewModel->GetLowerBelts() })
        {
            if (Belt)
            {
                Belt->RemoveAllFieldValueChangedDelegates(this);
            }
        }
        ViewModel = nullptr;
    }
}

void UROPWidgetQuickSlot::HandleBeltFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    /* 필드 3개뿐이라 벨트 전체를 다시 맞춘다 (칸 SetItem은 같은 객체면 무시) */
    const UROPViewModelQuickSlotBeltGroup* Belt = Cast<UROPViewModelQuickSlotBeltGroup>(Object);
    if (!Belt || !ViewModel)
    {
        return;
    }

    if (Belt == ViewModel->GetUpperBelts())      { RefreshBelt(Belt, UpperSlots); }
    else if (Belt == ViewModel->GetLowerBelts()) { RefreshBelt(Belt, LowerSlots); }
    
    RefreshUseButtons(); 
}

void UROPWidgetQuickSlot::RefreshBelt(const UROPViewModelQuickSlotBeltGroup* BeltGroup, const TArray<TObjectPtr<UROPWidgetQuickSlotItem>>& Slots)
{
    if (Slots.IsEmpty())
    {
        return;
    }

    /* 메인 칸 : 빈칸이어도 틀은 보인다. 선택 묶음이면 빨간 강조 */
    if (UROPWidgetQuickSlotItem* MainSlot = Slots[0])
    {
        MainSlot->SetItem(BeltGroup ? BeltGroup->GetMainItem() : nullptr);
        MainSlot->SetSelected(BeltGroup && BeltGroup->GetIsSelected());
    }

    /* 작은 사각형 : 다음 아이템이 있을 때만 보인다 (아이템이 하나뿐이면 모두 숨김) */
    for (int32 Index = 1; Index < Slots.Num(); ++Index)
    {
        UROPWidgetQuickSlotItem* PreviewSlot = Slots[Index];
        if (!PreviewSlot)
        {
            continue;
        }

        UROPViewModelInventoryItem* Item = (BeltGroup && BeltGroup->GetPreviewItems().IsValidIndex(Index - 1)) ? BeltGroup->GetPreviewItems()[Index - 1].Get() : nullptr;
        PreviewSlot->SetItem(Item);
        PreviewSlot->SetVisibility(Item ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetQuickSlot::RefreshUseButtons()
{
    const UROPViewModelQuickSlotBeltGroup* UpperBelt = ViewModel ? ViewModel->GetUpperBelts() : nullptr;
    const UROPViewModelQuickSlotBeltGroup* LowerBelt = ViewModel ? ViewModel->GetLowerBelts() : nullptr;

    if (Btn_Use_Up)
    {
        const bool bShow = UpperBelt && UpperBelt->GetIsSelected();
        Btn_Use_Up->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
    if (Btn_Use_Down)
    {
        const bool bShow = LowerBelt && LowerBelt->GetIsSelected();
        Btn_Use_Down->SetVisibility(bShow ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetQuickSlot::CollectSlots(const TArray<FName>& Names, TArray<TObjectPtr<UROPWidgetQuickSlotItem>>& OutSlots) const
{
    OutSlots.Reset();
    for (const FName& SlotName : Names)
    {
        UROPWidgetQuickSlotItem* SlotWidget = Cast<UROPWidgetQuickSlotItem>(GetWidgetFromName(SlotName));
        if (!SlotWidget)
        {
            UE_LOG(LogROPGame, Warning, TEXT("QuickSlot widget [%s] is missing or not UROPWidgetQuickSlotItem. Widget[%s]"), *SlotName.ToString(), *GetName());
        }
        /* null도 넣어 인덱스(0 = 메인)를 유지한다 */
        OutSlots.Add(SlotWidget);
    }
}
