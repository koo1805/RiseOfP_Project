// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelReviveGauge.h"

FText UROPViewModelReviveGauge::GetGaugeText() const
{
    return FText::Format(FText::FromString(TEXT("{0} / {1}")), FText::AsNumber(ReviveGauge), FText::AsNumber(MaxReviveGauge));
}

void UROPViewModelReviveGauge::SetIsAvailable(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsAvailable, bNewValue);
}

void UROPViewModelReviveGauge::SetReviveGauge(int32 NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(ReviveGauge, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetGaugePercent);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetGaugeText);
    }
}

void UROPViewModelReviveGauge::SetMaxReviveGauge(int32 NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxReviveGauge, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetGaugePercent);
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetGaugeText);
    }
}
