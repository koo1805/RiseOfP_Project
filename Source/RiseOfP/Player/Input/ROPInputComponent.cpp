// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInputComponent.h"

void UROPInputComponent::UnbindingInputMapping(const UROPInputConfig* InInputConfig, const TArray<uint32>& InBindingHandles)
{
    checkf(InInputConfig, TEXT("Input config invalid, can not proceed with binding"));

    for (const uint32 BindingHandle : InBindingHandles)
    {
        RemoveBindingByHandle(BindingHandle);
    }

    APlayerController* OwnerPlayerController = GetOwner<APlayerController>();
    if (OwnerPlayerController)
    {
        UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(OwnerPlayerController->GetLocalPlayer());
        if (Subsystem)
        {
            Subsystem->RemoveMappingContext(InInputConfig->MappingContext);
        }
    }
}
