// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetMonster.h"
#include <Net/UnrealNetwork.h>
#include <GameplayEffectExtension.h>

UROPAttributeSetMonster::UROPAttributeSetMonster()
{
    /* 기본값. 실제 값은 초기 GameplayEffect(AbilitySet)로 넣는다 */
    InitGroggyGauge(0.f);
    InitMaxGroggyGauge(100.f);
}

#pragma region[Parent Functions Override]
void UROPAttributeSetMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetMonster, GroggyGauge, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetMonster, MaxGroggyGauge, COND_None, REPNOTIFY_Always);
}

void UROPAttributeSetMonster::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
    Super::PreAttributeChange(Attribute, NewValue);

    if (Attribute == GetGroggyGaugeAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxGroggyGauge());
    }
    else if (Attribute == GetMaxGroggyGaugeAttribute())
    {
        NewValue = FMath::Max(NewValue, 0.f);
    }
}

void UROPAttributeSetMonster::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
    Super::PostAttributeChange(Attribute, OldValue, NewValue);

    if (Attribute == GetMaxGroggyGaugeAttribute())
    {
        ClampCurrentToMax(GetGroggyGaugeAttribute(), NewValue);
    }
}

void UROPAttributeSetMonster::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
    Super::PostGameplayEffectExecute(Data);

    if (Data.EvaluatedData.Attribute == GetGroggyGaugeAttribute())
    {
        SetGroggyGauge(FMath::Clamp(GetGroggyGauge(), 0.f, GetMaxGroggyGauge()));
    }
}
#pragma endregion

#pragma region[Replication Notify]
void UROPAttributeSetMonster::OnRep_GroggyGauge(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetMonster, GroggyGauge, OldValue);
}

void UROPAttributeSetMonster::OnRep_MaxGroggyGauge(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetMonster, MaxGroggyGauge, OldValue);
}
#pragma endregion
