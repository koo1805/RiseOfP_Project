// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInteractableInterface.h"

#include <GameFramework/Actor.h>

FVector IROPInteractableInterface::GetInteractionLocation() const
{
    const AActor* Actor = Cast<const AActor>(this);
    return Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}
