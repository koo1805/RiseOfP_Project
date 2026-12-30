// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPViewModelScreenFade.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPViewModelScreenFade)

void UROPViewModelScreenFade::SetBlackout(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bBlackout, bNewValue);
}

void UROPViewModelScreenFade::SetMenuDimHidden(bool bNewValue)
{
    UE_MVVM_SET_PROPERTY_VALUE(bMenuDimHidden, bNewValue);
}
