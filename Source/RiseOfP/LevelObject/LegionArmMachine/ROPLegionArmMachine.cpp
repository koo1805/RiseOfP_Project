// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPLegionArmMachine.h"
#include <Character/Components/ROPInteractableComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

AROPLegionArmMachine::AROPLegionArmMachine()
{
    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    InteractableComponent = CreateDefaultSubobject<UROPInteractableComponent>(TEXT("InteractableComponent"));
    checkf(InteractableComponent, TEXT("[%s], Invalid InteractableComponent"), LOG_CALLINFO);
    InteractableComponent->SetupAttachment(SceneRoot);
}

#pragma region [IROPInteractableInterface]
FGameplayTag AROPLegionArmMachine::GetInteractionEventTag(const AActor* Interactor) const
{
    return ROPGameplayTags::Event_Interact_LegionArmMachine;
}

FVector AROPLegionArmMachine::GetInteractionLocation() const
{
    return InteractableComponent->GetComponentLocation();
}

float AROPLegionArmMachine::GetInteractionRadius() const
{
    return InteractableComponent->GetScaledSphereRadius();
}
#pragma endregion
