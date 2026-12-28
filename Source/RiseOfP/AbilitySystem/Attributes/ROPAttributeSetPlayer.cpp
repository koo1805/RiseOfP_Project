// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetPlayer.h"
#include <Net/UnrealNetwork.h>
#include <GameplayEffectExtension.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>

UROPAttributeSetPlayer::UROPAttributeSetPlayer()
{
    /* 기본값. 실제 값은 초기 GameplayEffect(AbilitySet)로 넣는다 */
    InitStamina(100.f);
    InitMaxStamina(100.f);
    InitFable(0.f);
    InitMaxFable(DefaultFableUnitCount * FablePointsPerUnit);
    InitLegionGauge(DefaultMaxLegionGauge);
    InitMaxLegionGauge(DefaultMaxLegionGauge);
    InitAttackStaminaReduction(0.f);
    InitDodgeStaminaReduction(0.f);
}

#pragma region[Parent Functions Override]
void UROPAttributeSetPlayer::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, Stamina, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, MaxStamina, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, Fable, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, MaxFable, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, LegionGauge, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, MaxLegionGauge, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, AttackStaminaReduction, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, DodgeStaminaReduction, COND_None, REPNOTIFY_Always);
}

void UROPAttributeSetPlayer::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
    Super::PreAttributeChange(Attribute, NewValue);

    if (Attribute == GetStaminaAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxStamina());
    }
    else if (Attribute == GetFableAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxFable());
    }
    else if (Attribute == GetLegionGaugeAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxLegionGauge());
    }
    else if (Attribute == GetMaxStaminaAttribute() || Attribute == GetMaxFableAttribute() || Attribute == GetMaxLegionGaugeAttribute())
    {
        NewValue = FMath::Max(NewValue, 0.f);
    }
    else if (Attribute == GetAttackStaminaReductionAttribute() || Attribute == GetDodgeStaminaReductionAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, 1.f);
    }
}

void UROPAttributeSetPlayer::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
    Super::PostAttributeChange(Attribute, OldValue, NewValue);

    /* 최대값이 줄면 현재값도 맞춘다 */
    if (Attribute == GetMaxStaminaAttribute())
    {
        ClampCurrentToMax(GetStaminaAttribute(), NewValue);
    }
    else if (Attribute == GetMaxFableAttribute())
    {
        ClampCurrentToMax(GetFableAttribute(), NewValue);
    }
    else if (Attribute == GetMaxLegionGaugeAttribute())
    {
        ClampCurrentToMax(GetLegionGaugeAttribute(), NewValue);
    }
}

void UROPAttributeSetPlayer::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
    Super::PostGameplayEffectExecute(Data);

    if (Data.EvaluatedData.Attribute == GetStaminaAttribute())
    {
        /* 이번 적용 전의 값 (자르기 전 값에서 이번에 더해진 양을 뺀다) */
        const float PreviousStamina = GetStamina() - Data.EvaluatedData.Magnitude;

        SetStamina(FMath::Clamp(GetStamina(), 0.f, GetMaxStamina()));

        /* 양수에서 막 0이 된 순간을 ASC에 알린다. 이미 0인 상태에서 또 소모된 것은 알리지 않는다 (유예가 계속 이어지지 않게) */
        if (PreviousStamina > 0.f && GetStamina() <= 0.f)
        {
            if (UROPAbilitySystemComponent* ROPASC = Cast<UROPAbilitySystemComponent>(GetOwningAbilitySystemComponent()))
            {
                ROPASC->NotifyStaminaExhausted();
            }
        }
         
        if (GetStamina() <= 0.f)
        {
            //스태미나가 0이되었을때 탈진 이벤트 발생
            UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwningActor(), ROPGameplayTags::Event_Character_Stamina_Exhausted, FGameplayEventData());
        }
    }
    else if (Data.EvaluatedData.Attribute == GetFableAttribute())
    {
        SetFable(FMath::Clamp(GetFable(), 0.f, GetMaxFable()));
    }
    else if (Data.EvaluatedData.Attribute == GetLegionGaugeAttribute())
    {
        SetLegionGauge(FMath::Clamp(GetLegionGauge(), 0.f, GetMaxLegionGauge()));
    }
}
#pragma endregion

#pragma region[Stamina]
float UROPAttributeSetPlayer::ApplyAttackStaminaReduction(const UAbilitySystemComponent* ASC, float Cost)
{
    return ApplyStaminaReduction(ASC, GetAttackStaminaReductionAttribute(), Cost);
}

float UROPAttributeSetPlayer::ApplyDodgeStaminaReduction(const UAbilitySystemComponent* ASC, float Cost)
{
    return ApplyStaminaReduction(ASC, GetDodgeStaminaReductionAttribute(), Cost);
}

float UROPAttributeSetPlayer::ApplyStaminaReduction(const UAbilitySystemComponent* ASC, const FGameplayAttribute& ReductionAttribute, float Cost)
{
    if (!ASC || !ASC->HasAttributeSetForAttribute(ReductionAttribute))
    {
        return Cost;
    }

    const float Reduction = FMath::Clamp(ASC->GetNumericAttribute(ReductionAttribute), 0.f, 1.f);
    return FMath::Max(Cost * (1.f - Reduction), 0.f);
}
#pragma endregion

#pragma region[Replication Notify]
void UROPAttributeSetPlayer::OnRep_Stamina(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, Stamina, OldValue);
}

void UROPAttributeSetPlayer::OnRep_MaxStamina(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, MaxStamina, OldValue);
}

void UROPAttributeSetPlayer::OnRep_Fable(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, Fable, OldValue);
}

void UROPAttributeSetPlayer::OnRep_MaxFable(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, MaxFable, OldValue);
}

void UROPAttributeSetPlayer::OnRep_LegionGauge(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, LegionGauge, OldValue);
}

void UROPAttributeSetPlayer::OnRep_MaxLegionGauge(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, MaxLegionGauge, OldValue);
}

void UROPAttributeSetPlayer::OnRep_AttackStaminaReduction(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, AttackStaminaReduction, OldValue);
}

void UROPAttributeSetPlayer::OnRep_DodgeStaminaReduction(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, DodgeStaminaReduction, OldValue);
}
#pragma endregion
