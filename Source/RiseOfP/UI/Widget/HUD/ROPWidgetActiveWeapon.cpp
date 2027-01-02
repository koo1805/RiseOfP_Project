#include "ROPWidgetActiveWeapon.h"
#include <Animation/WidgetAnimation.h>
#include <Components/Image.h>
#include <Engine/GameInstance.h>
#include <Engine/Texture2D.h>
#include <MVVMGameSubsystem.h>
#include <Types/MVVMViewModelCollection.h>
#include <Types/MVVMViewModelContext.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <UI/ViewModel/ROPViewModelActiveWeapon.h>
#include <UI/Widget/Common/ROPWidgetKeyButton.h>
#include <UI/Widget/HUD/ROPWidgetDurabilityGauge.h>
#include <UI/Widget/HUD/ROPWidgetFableSlotUnit.h>

void UROPWidgetActiveWeapon::NativeConstruct()
{
    Super::NativeConstruct();

    CollectFableWidgets();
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
        ViewModel->AddFieldValueChangedDelegate(FDescriptor::Fable, Delegate);
    }
    else
    {
        UE_LOG(LogROPGame, Warning, TEXT("ActiveWeapon viewmodel [%s] not found. Widget[%s] shows an empty slot."), *ViewModelName.ToString(), *GetName());
    }

    RefreshIcon();
    RefreshDurability();

    ShownFable.Reset();
    RefreshFable();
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
    else if (FieldId == FDescriptor::Fable)      { RefreshFable(); }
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

#pragma region [Fable]
void UROPWidgetActiveWeapon::CollectFableWidgets()
{
    auto FindUnits = [this](const TCHAR* Prefix, int32 Count, TArray<TWeakObjectPtr<UROPWidgetFableSlotUnit>>& OutUnits)
    {
        OutUnits.Reset();
        for (int32 Index = 1; Index <= Count; ++Index)
        {
            OutUnits.Add(Cast<UROPWidgetFableSlotUnit>(GetWidgetFromName(*FString::Printf(TEXT("%s%d"), Prefix, Index))));
        }
    };
    auto FindKey = [this](const TCHAR* Name) { return Cast<UROPWidgetKeyButton>(GetWidgetFromName(Name)); };

    FindUnits(TEXT("BladeUnit_"), 4, BladeWidgets.Units);
    BladeWidgets.Keys = { FindKey(TEXT("Btn_Fable_Blade_0")), FindKey(TEXT("Btn_Fable_Blade_1")), FindKey(TEXT("Btn_Fable_Blade_2")) };
    BladeWidgets.Arrows = { nullptr, GetWidgetFromName(TEXT("Img_Fable_Arrow_1")), GetWidgetFromName(TEXT("Img_Fable_Arrow_2")) };
    BladeWidgets.TypeIcon = Cast<UImage>(GetWidgetFromName(TEXT("Icon_FableType_Blade")));
    BladeWidgets.BuffEffect = GetWidgetFromName(TEXT("FX_Abnormal_Blade"));
    BladeWidgets.KeyGroup = GetWidgetFromName(TEXT("Group_Blade_FableBtn"));

    FindUnits(TEXT("HandleUnit_"), 3, HandleWidgets.Units);
    HandleWidgets.Keys = { FindKey(TEXT("Btn_Fable_Handle_0")), FindKey(TEXT("Btn_Fable_Handle_1")) };
    HandleWidgets.Arrows = { nullptr, GetWidgetFromName(TEXT("Img_Fable_Arrow")) };
    HandleWidgets.TypeIcon = Cast<UImage>(GetWidgetFromName(TEXT("Icon_FableType_Handle")));
    HandleWidgets.BuffEffect = GetWidgetFromName(TEXT("FX_Abnormal_Handle"));
    HandleWidgets.KeyGroup = GetWidgetFromName(TEXT("Group_Handle_FableBtn"));
}

void UROPWidgetActiveWeapon::RefreshFable()
{
    const FROPActiveWeaponFable New = ViewModel ? ViewModel->GetFable() : FROPActiveWeaponFable();
    const bool bFirst = !ShownFable.IsSet();
    const FROPActiveWeaponFable Old = ShownFable.Get(FROPActiveWeaponFable());
    ShownFable = New;

    SetPartVisible(Fable, New.Blade.bValid || New.Handle.bValid);

    /* 칸 수나 페이블아츠가 바뀐 쪽만 번쩍인다 */
    const bool bCommonChanged = !bFirst && (Old.EntryId != New.EntryId || Old.Units != New.Units);
    auto IsSideChanged = [bFirst, bCommonChanged](const FROPWeaponFableSide& OldSide, const FROPWeaponFableSide& NewSide)
    {
        return !bFirst && (bCommonChanged || OldSide.StartAction != NewSide.StartAction || OldSide.ActiveCount != NewSide.ActiveCount);
    };
    const bool bBladeChanged = IsSideChanged(Old.Blade, New.Blade);
    const bool bHandleChanged = IsSideChanged(Old.Handle, New.Handle);

    RefreshFableSide(BladeWidgets, New.Blade, New.BladeKey, bBladeChanged);
    RefreshFableSide(HandleWidgets, New.Handle, New.HandleKey, bHandleChanged);

    /* 손잡이는 가드 키를 누른 채 누른다 */
    const float HandleOpacity = New.Handle.EnabledKeyCount > 0 ? 1.f : DisabledKeyOpacity;
    if (Btn_Fable_Guard)
    {
        Btn_Fable_Guard->SetKeyButton(New.GuardKey, FText::GetEmpty());
        Btn_Fable_Guard->SetRenderOpacity(HandleOpacity);
    }
    if (Img_Plus_1)
    {
        Img_Plus_1->SetRenderOpacity(HandleOpacity);
    }

    /* 배경 번쩍임 : 쓰는 중이거나 칸이 줄어든 때에는 재생하지 않는다 */
    if (!New.bInUse && New.Units >= Old.Units)
    {
        if (bBladeChanged && New.Blade.ActiveCount > 0 && Ani_FableActive_Blade)
        {
            PlayAnimation(Ani_FableActive_Blade);
        }
        if (bHandleChanged && New.Handle.ActiveCount > 0 && Ani_FableActive_Handle)
        {
            PlayAnimation(Ani_FableActive_Handle);
        }
    }
}

void UROPWidgetActiveWeapon::RefreshFableSide(const FFableSideWidgets& Widgets, const FROPWeaponFableSide& Side, FName KeyName, bool bChanged) const
{
    for (int32 Index = 0; Index < Widgets.Units.Num(); ++Index)
    {
        if (UROPWidgetFableSlotUnit* Unit = Widgets.Units[Index].Get())
        {
            SetPartVisible(Unit, Side.bValid && Index < Side.SlotCount);
            Unit->SetActive(Index < Side.ActiveCount, bChanged);
            if (bChanged && Index < Side.JustConsumed)
            {
                Unit->PlayUse();
            }
        }
    }

    const int32 KeyCount = Side.InputStyle == EROPFableInputStyle::Combo ? Widgets.Keys.Num() : 1;
    for (int32 Index = 0; Index < Widgets.Keys.Num(); ++Index)
    {
        const float Opacity = Index < Side.EnabledKeyCount ? 1.f : DisabledKeyOpacity;
        if (UROPWidgetKeyButton* Key = Widgets.Keys[Index].Get())
        {
            SetPartVisible(Key, Index < KeyCount);
            Key->SetKeyButton(KeyName, FText::GetEmpty());
            Key->SetHoldGuide(Side.InputStyle == EROPFableInputStyle::Hold);
            Key->SetRenderOpacity(Opacity);
        }
        if (UWidget* Arrow = Widgets.Arrows[Index].Get())
        {
            SetPartVisible(Arrow, Index < KeyCount);
            Arrow->SetRenderOpacity(Opacity);
        }
    }

    SetPartVisible(Widgets.KeyGroup.Get(), Side.bValid);
    SetPartVisible(Widgets.BuffEffect.Get(), Side.bValid && Side.bBuffActive);

    if (UImage* TypeIcon = Widgets.TypeIcon.Get())
    {
        const TObjectPtr<UTexture2D>* Icon = Side.bValid ? FableTypeIcons.Find(Side.Type) : nullptr;
        if (Icon && *Icon)
        {
            TypeIcon->SetBrushFromTexture(*Icon, false);
        }
        SetPartVisible(TypeIcon, Icon && *Icon);
    }
}
#pragma endregion
