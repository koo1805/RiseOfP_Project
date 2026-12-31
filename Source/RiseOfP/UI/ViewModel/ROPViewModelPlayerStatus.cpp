// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelPlayerStatus.h"

void UROPViewModelPlayerStatus::SetHealth(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(Health, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
    }
}

void UROPViewModelPlayerStatus::SetMaxHealth(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
    }
}

void UROPViewModelPlayerStatus::SetGuardRegain(float NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(GuardRegain, NewValue);
}

void UROPViewModelPlayerStatus::SetStamina(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(Stamina, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetStaminaPercent);
    }
}

void UROPViewModelPlayerStatus::SetMaxStamina(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxStamina, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetStaminaPercent);
    }
}

void UROPViewModelPlayerStatus::SetFable(float NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(Fable, NewValue);
}

void UROPViewModelPlayerStatus::SetMaxFable(float NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(MaxFable, NewValue);
}

void UROPViewModelPlayerStatus::SetLegionGauge(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(LegionGauge, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetLegionGaugePercent);
    }
}

void UROPViewModelPlayerStatus::SetMaxLegionGauge(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxLegionGauge, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetLegionGaugePercent);
    }
}
