// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPDamageEventSubsystem.h"

void UROPDamageEventSubsystem::BroadcastDamageApplied(const FROPDamageEvent& DamageEvent)
{
    OnDamageApplied.Broadcast(DamageEvent);
}
