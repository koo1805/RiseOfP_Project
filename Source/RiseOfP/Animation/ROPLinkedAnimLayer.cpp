// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPLinkedAnimLayer.h"
#include <Animation/ROPAnimInstance.h>

UROPAnimInstance* UROPLinkedAnimLayer::GetOwnerCharacterAnimInstance() const
{
    return Cast<UROPAnimInstance>(GetOwningComponent()->GetAnimInstance());
}