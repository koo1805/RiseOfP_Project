// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelPartyMember.h"

void UROPViewModelPartyMember::SetIsAvailable(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsAvailable, bNewValue);
}

void UROPViewModelPartyMember::SetMemberName(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(MemberName, NewValue);
}

void UROPViewModelPartyMember::SetHealth(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(Health, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
    }
}

void UROPViewModelPartyMember::SetMaxHealth(float NewValue)
{
    if (UE_MVVM_SET_PROPERTY_VALUE(MaxHealth, NewValue))
    {
        UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetHealthPercent);
    }
}

void UROPViewModelPartyMember::SetIsDowned(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsDowned, bNewValue);
}

void UROPViewModelPartyMember::SetIsDead(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bIsDead, bNewValue);
}
