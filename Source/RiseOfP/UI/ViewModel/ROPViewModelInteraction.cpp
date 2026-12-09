// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelInteraction.h"

void UROPViewModelInteraction::SetHasTarget(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bHasTarget, bNewValue);
}

void UROPViewModelInteraction::SetInteractionText(const FText& NewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(InteractionText, NewValue);
}
