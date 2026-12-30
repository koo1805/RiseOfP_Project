// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetBase.h"

void UROPAttributeSetBase::ClampCurrentToMax(const FGameplayAttribute& CurrentAttribute, float NewMaxValue) const
{
    UAbilitySystemComponent* OwnerASC = GetOwningAbilitySystemComponent();
    if (!IsValid(OwnerASC) || !CurrentAttribute.IsValid())
    {
        return;
    }

    /* 현재값은 서버가 맞춰서 복제한다. 클라이언트에서는 최대값을 복제받는 도중 이전 값이 잠깐 들어오므로,
       여기서 맞추면 이미 받은 현재값이 잘못 깎인다 */
    if (!OwnerASC->IsOwnerActorAuthoritative())
    {
        return;
    }

    if (OwnerASC->GetNumericAttributeBase(CurrentAttribute) > NewMaxValue)
    {
        OwnerASC->SetNumericAttributeBase(CurrentAttribute, NewMaxValue);
    }
}
