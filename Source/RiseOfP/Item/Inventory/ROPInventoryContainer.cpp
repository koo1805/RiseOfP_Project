// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPInventoryContainer.h"
#include <Item/Components/ROPInventoryManagerComponent.h>

void FROPInventoryEntry::PreReplicatedRemove(const FROPInventoryContainer& InArraySerializer)
{
    if (UROPInventoryManagerComponent* OwnerComponent = InArraySerializer.OwnerComponent)
    {
        OwnerComponent->HandleEntryRemoved(*this);
    }
}

void FROPInventoryEntry::PostReplicatedAdd(const FROPInventoryContainer& InArraySerializer)
{
    if (UROPInventoryManagerComponent* OwnerComponent = InArraySerializer.OwnerComponent)
    {
        OwnerComponent->HandleEntryAdded(*this);
    }
}

void FROPInventoryEntry::PostReplicatedChange(const FROPInventoryContainer& InArraySerializer)
{
    if (UROPInventoryManagerComponent* OwnerComponent = InArraySerializer.OwnerComponent)
    {
        OwnerComponent->HandleEntryChanged(*this);
    }
}
