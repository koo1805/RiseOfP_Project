// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelBossStatus.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPViewModelBossStatus)

void UROPViewModelBossStatus::SetIsVisible(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsVisible, bNewValue);
}

void UROPViewModelBossStatus::SetBossName(const FText& NewValue)
{
    /* FText는 값 비교가 되지 않아 매번 알린다 (보스가 바뀔 때만 불린다) */
    BossName = NewValue;
    UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(BossName);
}

void UROPViewModelBossStatus::SetHealth(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(Health, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
    }
}

void UROPViewModelBossStatus::SetHealthRegain(float NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(HealthRegain, NewValue);
}

void UROPViewModelBossStatus::SetMaxHealth(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
    }
}

void UROPViewModelBossStatus::SetDealtDamage(float NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(DealtDamage, NewValue);
}
