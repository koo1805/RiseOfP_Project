// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelUIScreen.h"

void UROPViewModelUIScreen::SetInputSuspended(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bInputSuspended, bNewValue);
}
