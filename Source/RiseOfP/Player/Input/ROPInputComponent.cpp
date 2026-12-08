// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInputComponent.h"

void UROPInputComponent::UnbindingInputMapping(const UROPInputConfig* InInputConfig, const TArray<uint32>& InBindingHandles)
{
    checkf(InInputConfig, TEXT("Input config invalid, can not proceed with binding"));

    APlayerController* OwnerPlayerController = GetOwner<APlayerController>();
    checkf(OwnerPlayerController, TEXT("PlayerController invalid, can not proceed with binding"));

    UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OwnerPlayerController->GetLocalPlayer());
    verifyf(Subsystem, TEXT("Invalid EnhancedInput Subsystem, can not Input Unbinding"));

    for (const uint32 BindingHandle : InBindingHandles)
    {
        RemoveBindingByHandle(BindingHandle);
    }

    Subsystem->RemoveMappingContext(InInputConfig->MappingContext);
}
