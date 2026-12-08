// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetCommon.h"
#include <Net/UnrealNetwork.h>
#include <GameplayEffectExtension.h>

UROPAttributeSetCommon::UROPAttributeSetCommon()
{
    /* 기본값. 실제 값은 초기 GameplayEffect(AbilitySet)로 넣는다 */
    InitHealth(0.f);
    InitMaxHealth(0.f);
    InitAttackPower(0.f);
    InitDefense(0.f);
    InitIncomingDamage(0.f);
}

#pragma region[Parent Functions Override]
void UROPAttributeSetCommon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetCommon, Health, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetCommon, MaxHealth, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetCommon, AttackPower, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetCommon, Defense, COND_None, REPNOTIFY_Always);
}

void UROPAttributeSetCommon::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
    Super::PreAttributeChange(Attribute, NewValue);

    if (Attribute == GetHealthAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
    }
    else if (Attribute == GetMaxHealthAttribute())
    {
        NewValue = FMath::Max(NewValue, 1.f);
    }
}

void UROPAttributeSetCommon::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
    Super::PostAttributeChange(Attribute, OldValue, NewValue);

    /* 최대 체력이 줄면 현재 체력도 맞춘다 */
    if (Attribute == GetMaxHealthAttribute())
    {
        ClampCurrentToMax(GetHealthAttribute(), NewValue);
    }
}

void UROPAttributeSetCommon::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
    Super::PostGameplayEffectExecute(Data);

    if (Data.EvaluatedData.Attribute == GetIncomingDamageAttribute())
    {
        /* 받은 피해를 체력에 반영하고 메타 Attribute는 비운다 */
        const float Damage = GetIncomingDamage();
        SetIncomingDamage(0.f);

        if (Damage > 0.f)
        {
            SetHealth(FMath::Clamp(GetHealth() - Damage, 0.f, GetMaxHealth()));
        }
    }
    else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
    {
        SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
    }
}
#pragma endregion

#pragma region[Replication Notify]
void UROPAttributeSetCommon::OnRep_Health(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetCommon, Health, OldValue);
}

void UROPAttributeSetCommon::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetCommon, MaxHealth, OldValue);
}

void UROPAttributeSetCommon::OnRep_AttackPower(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetCommon, AttackPower, OldValue);
}

void UROPAttributeSetCommon::OnRep_Defense(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetCommon, Defense, OldValue);
}
#pragma endregion
