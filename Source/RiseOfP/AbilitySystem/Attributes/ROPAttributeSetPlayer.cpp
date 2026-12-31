// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetPlayer.h"
#include <Net/UnrealNetwork.h>
#include <GameplayEffectExtension.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <AbilitySystem/Component/ROPAbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <HAL/IConsoleManager.h>

static TAutoConsoleVariable<int32> CVarROPDebugGuardRegain(
    TEXT("ROP.Debug.GuardRegain"),
    0,
    TEXT("1 : 가드 리게인이 쌓이고, 회복되고, 사라질 때 로그를 남긴다 (서버)"));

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
    InitGuardRegain(0.f);
    InitMaxGuardRegain(0.f);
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
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, GuardRegain, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetPlayer, MaxGuardRegain, COND_None, REPNOTIFY_Always);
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
    else if (Attribute == GetGuardRegainAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxGuardRegain());
    }
    else if (Attribute == GetMaxStaminaAttribute() || Attribute == GetMaxFableAttribute() || Attribute == GetMaxLegionGaugeAttribute() || Attribute == GetMaxGuardRegainAttribute())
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
    else if (Attribute == GetMaxGuardRegainAttribute())
    {
        ClampCurrentToMax(GetGuardRegainAttribute(), NewValue);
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
    else if (Data.EvaluatedData.Attribute == GetGuardRegainAttribute())
    {
        SetGuardRegain(FMath::Clamp(GetGuardRegain(), 0.f, GetMaxGuardRegain()));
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

#pragma region[Guard Regain]
void UROPAttributeSetPlayer::AddGuardRegain(UAbilitySystemComponent* ASC, float LostHealth, const TCHAR* Reason)
{
    if (!ASC || !ASC->IsOwnerActorAuthoritative() || !ASC->HasAttributeSetForAttribute(GetGuardRegainAttribute()) || LostHealth <= 0.f)
    {
        return;
    }

    /* 이 타격으로 쓰러졌으면 쌓지 않는다 (기절 처리가 이미 비웠다) */
    const float Health = ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute());
    if (Health <= 0.f)
    {
        return;
    }

    const float OldRegain = ASC->GetNumericAttributeBase(GetGuardRegainAttribute());
    const float MaxRegain = ASC->GetNumericAttribute(GetMaxGuardRegainAttribute());
    const float NewRegain = FMath::Clamp(OldRegain + LostHealth, 0.f, MaxRegain);
    ASC->SetNumericAttributeBase(GetGuardRegainAttribute(), NewRegain);

    if (CVarROPDebugGuardRegain.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("GuardRegain add (%s) : %s lost %.1f, regain %.1f -> %.1f / %.1f, health %.1f"),
            Reason, *GetNameSafe(ASC->GetAvatarActor()), LostHealth, OldRegain, NewRegain, MaxRegain, Health);
    }
}

float UROPAttributeSetPlayer::RecoverHealthFromGuardRegain(UAbilitySystemComponent* ASC, float HealRatio, const TCHAR* Reason)
{
    if (!ASC || !ASC->IsOwnerActorAuthoritative() || !ASC->HasAttributeSetForAttribute(GetGuardRegainAttribute()) || HealRatio <= 0.f)
    {
        return 0.f;
    }

    const FGameplayAttribute HealthAttribute = UROPAttributeSetCommon::GetHealthAttribute();
    const float OldHealth = ASC->GetNumericAttributeBase(HealthAttribute);
    const float OldRegain = ASC->GetNumericAttributeBase(GetGuardRegainAttribute());

    /* 쓰러진 상태에서는 회복하지 않는다 (체력이 다시 차면 안 된다) */
    if (OldRegain <= 0.f || OldHealth <= 0.f)
    {
        return 0.f;
    }

    const float MaxRegain = ASC->GetNumericAttribute(GetMaxGuardRegainAttribute());
    const float MissingHealth = FMath::Max(ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute()) - OldHealth, 0.f);
    const float Requested = MaxRegain * HealRatio;
    const float Healed = FMath::Min3(Requested, OldRegain, MissingHealth);
    if (Healed <= 0.f)
    {
        return 0.f;
    }

    ASC->SetNumericAttributeBase(HealthAttribute, OldHealth + Healed);
    ASC->SetNumericAttributeBase(GetGuardRegainAttribute(), OldRegain - Healed);

    if (CVarROPDebugGuardRegain.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("GuardRegain heal (%s) : %s max %.1f x %.4f = %.1f, healed %.1f, regain %.1f -> %.1f, health %.1f -> %.1f"),
            Reason, *GetNameSafe(ASC->GetAvatarActor()), MaxRegain, HealRatio, Requested, Healed, OldRegain, OldRegain - Healed, OldHealth, OldHealth + Healed);
    }
    return Healed;
}

void UROPAttributeSetPlayer::ClearGuardRegain(UAbilitySystemComponent* ASC, const TCHAR* Reason)
{
    if (!ASC || !ASC->IsOwnerActorAuthoritative() || !ASC->HasAttributeSetForAttribute(GetGuardRegainAttribute()))
    {
        return;
    }

    const float OldRegain = ASC->GetNumericAttributeBase(GetGuardRegainAttribute());
    if (OldRegain <= 0.f)
    {
        return;
    }

    ASC->SetNumericAttributeBase(GetGuardRegainAttribute(), 0.f);

    if (CVarROPDebugGuardRegain.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("GuardRegain clear (%s) : %s regain %.1f -> 0"), Reason, *GetNameSafe(ASC->GetAvatarActor()), OldRegain);
    }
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

void UROPAttributeSetPlayer::OnRep_GuardRegain(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, GuardRegain, OldValue);
}

void UROPAttributeSetPlayer::OnRep_MaxGuardRegain(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetPlayer, MaxGuardRegain, OldValue);
}
#pragma endregion
