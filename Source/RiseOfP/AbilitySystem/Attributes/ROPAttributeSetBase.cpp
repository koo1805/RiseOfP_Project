// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetBase.h"

void UROPAttributeSetBase::ClampCurrentToMax(const FGameplayAttribute& CurrentAttribute, float NewMaxValue) const
{
    UAbilitySystemComponent* OwnerASC = GetOwningAbilitySystemComponent();
    if (!IsValid(OwnerASC) || !CurrentAttribute.IsValid())
    {
        return;
    }

    if (OwnerASC->GetNumericAttributeBase(CurrentAttribute) > NewMaxValue)
    {
        OwnerASC->SetNumericAttributeBase(CurrentAttribute, NewMaxValue);
    }
}
