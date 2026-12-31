#include "ROPWidgetActiveWeapon.h"
#include <Components/Image.h>
#include <Engine/GameInstance.h>
#include <Engine/Texture2D.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <UI/ViewModel/ROPViewModelActiveWeapon.h>
#include <UI/Widget/HUD/ROPWidgetDurabilityGauge.h>

void UROPWidgetActiveWeapon::NativeConstruct()
{
    Super::NativeConstruct();

    BindViewModel();
}

void UROPWidgetActiveWeapon::NativeDestruct()
{
    UnbindViewModel();

    Super::NativeDestruct();
}

void UROPWidgetActiveWeapon::BindViewModel()
{
    UnbindViewModel();

    const UGameInstance* GameInstance = GetGameInstance();
    UMVVMGameSubsystem* MVVMSubsystem = GameInstance ? GameInstance->GetSubsystem<UMVVMGameSubsystem>() : nullptr;
    UMVVMViewModelCollectionObject* Collection = MVVMSubsystem ? MVVMSubsystem->GetViewModelCollection() : nullptr;
    if (Collection)
    {
        FMVVMViewModelContext Context;
        Context.ContextClass = UROPViewModelActiveWeapon::StaticClass();
        Context.ContextName = ViewModelName;
        ViewModel = Cast<UROPViewModelActiveWeapon>(Collection->FindViewModelInstance(Context));
    }

    if (ViewModel)
    {
        using FDescriptor = UROPViewModelActiveWeapon::FFieldNotificationClassDescriptor;
        const INotifyFieldValueChanged::FFieldValueChangedDelegate Delegate =
            INotifyFieldValueChanged::FFieldValueChangedDelegate::CreateUObject(this, &ThisClass::HandleViewModelFieldChanged);

        ViewModel->AddFieldValueChangedDelegate(FDescriptor::WeaponIcon, Delegate);
        ViewModel->AddFieldValueChangedDelegate(FDescriptor::Durability, Delegate);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("ActiveWeapon viewmodel [%s] not found. Widget[%s] shows an empty slot."), *ViewModelName.ToString(), *GetName());
    }

    RefreshIcon();
    RefreshDurability();
}

void UROPWidgetActiveWeapon::UnbindViewModel()
{
    if (ViewModel)
    {
        ViewModel->RemoveAllFieldValueChangedDelegates(this);
        ViewModel = nullptr;
    }
}

void UROPWidgetActiveWeapon::HandleViewModelFieldChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId)
{
    using FDescriptor = UROPViewModelActiveWeapon::FFieldNotificationClassDescriptor;

    if (FieldId == FDescriptor::WeaponIcon)      { RefreshIcon(); }
    else if (FieldId == FDescriptor::Durability) { RefreshDurability(); }
}

void UROPWidgetActiveWeapon::RefreshIcon()
{
    const FROPActiveWeaponIcon Icon = ViewModel ? ViewModel->GetWeaponIcon() : FROPActiveWeaponIcon();
    const bool bSinglePart = Icon.bHasWeapon && !Icon.bSeparateParts;

    SetPartVisible(BG_Heroic, bSinglePart);
    SetPartVisible(BG_Blade, !bSinglePart);
    SetPartVisible(BG_Handle, !bSinglePart);
    SetPartVisible(Group_Normal, !bSinglePart);

    SetPartIcon(Img_Heroic, bSinglePart ? Icon.Icon : nullptr);
    SetPartIcon(Img_Blade, Icon.bSeparateParts ? Icon.BladeIcon : nullptr);
    SetPartIcon(Img_Handle, Icon.bSeparateParts ? Icon.HandleIcon : nullptr);

    if (Img_EquipSlot)
    {
        const TObjectPtr<UTexture2D>* NumberIcon = Icon.bHasWeapon ? SlotNumberIcons.Find(Icon.SlotTag) : nullptr;
        if (NumberIcon && *NumberIcon)
        {
            Img_EquipSlot->SetBrushFromTexture(*NumberIcon, false);
        }
        SetPartVisible(Img_EquipSlot, NumberIcon != nullptr);
    }

    RefreshColors();
}

void UROPWidgetActiveWeapon::RefreshDurability()
{
    if (DPad_Durability)
    {
        const FROPActiveWeaponDurability Durability = ViewModel ? ViewModel->GetDurability() : FROPActiveWeaponDurability();
        DPad_Durability->SetDurability(Durability);
        SetPartVisible(DPad_Durability, Durability.bHasDurability);
    }

    RefreshColors();
}

void UROPWidgetActiveWeapon::RefreshColors()
{
    FLinearColor BackgroundColor = EmptyBackgroundColor;
    FLinearColor IconColor = FLinearColor::White;

    if (ViewModel && ViewModel->GetWeaponIcon().bHasWeapon)
    {
        switch (ViewModel->GetDurability().Stage)
        {
        case EROPDurabilityStage::Warning:
            BackgroundColor = WarningBackgroundColor;
            break;

        case EROPDurabilityStage::Broken:
            BackgroundColor = BrokenBackgroundColor;
            IconColor = BrokenIconColor;
            break;

        default:
            BackgroundColor = FLinearColor::White;
            break;
        }
    }

    for (UImage* Background : { BG_Heroic.Get(), BG_Blade.Get(), BG_Handle.Get() })
    {
        if (Background)
        {
            Background->SetColorAndOpacity(BackgroundColor);
        }
    }
    for (UImage* Icon : { Img_Heroic.Get(), Img_Blade.Get(), Img_Handle.Get() })
    {
        if (Icon)
        {
            Icon->SetColorAndOpacity(IconColor);
        }
    }
}

void UROPWidgetActiveWeapon::SetPartVisible(UWidget* Part, bool bVisible) const
{
    if (Part)
    {
        Part->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
    }
}

void UROPWidgetActiveWeapon::SetPartIcon(UImage* Part, const TSoftObjectPtr<UTexture2D>& Icon) const
{
    if (Part && !Icon.IsNull())
    {
        Part->SetBrushFromSoftTexture(Icon, false);
    }
    SetPartVisible(Part, !Icon.IsNull());
}
