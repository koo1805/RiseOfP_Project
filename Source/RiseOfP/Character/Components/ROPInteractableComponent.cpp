// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInteractableComponent.h"

#include <GlobalDefines/ROPCollisionDefines.h>

UROPInteractableComponent::UROPInteractableComponent(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    PrimaryComponentTick.bCanEverTick = false;

    InitSphereRadius(120.f);
    SetCollisionProfileName(ROPCollision::Profile::Interactable);
    SetGenerateOverlapEvents(true);
    SetCanEverAffectNavigation(false);
    SetHiddenInGame(true);
    bReturnMaterialOnMove = false;
}

void UROPInteractableComponent::NotifyInteractionStateChanged()
{
    OnInteractionStateChanged.Broadcast(this);
}

void UROPInteractableComponent::SetInteractionEnabled(bool bEnabled)
{
    SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
    NotifyInteractionStateChanged();
}
