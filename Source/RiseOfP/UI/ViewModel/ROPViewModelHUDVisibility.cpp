// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelHUDVisibility.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPViewModelHUDVisibility)

void UROPViewModelHUDVisibility::SetHiddenFlags(EROPHUDHiddenFlags NewFlags)
{
    UE_MVVM_SET_PROPERTY_VALUE(HiddenFlags, static_cast<uint8>(NewFlags));
}
