// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetMonster.h"
#include <Net/UnrealNetwork.h>
#include <GameplayEffectExtension.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <HAL/IConsoleManager.h>
#include <TimerManager.h>

static TAutoConsoleVariable<int32> CVarROPDebugMonsterRegain(
    TEXT("ROP.Debug.MonsterRegain"),
    0,
    TEXT("1 : 몬스터 리게인이 쌓이고, 회복을 시작하고, 끝날 때 로그를 남긴다 (서버)"));

UROPAttributeSetMonster::UROPAttributeSetMonster()
{
    /* 기본값. 실제 값은 초기 GameplayEffect(AbilitySet)로 넣는다 */
    InitGroggyGauge(0.f);
    InitMaxGroggyGauge(100.f);
    InitHealthRegain(0.f);
}

#pragma region[Parent Functions Override]
void UROPAttributeSetMonster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetMonster, GroggyGauge, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetMonster, MaxGroggyGauge, COND_None, REPNOTIFY_Always);
    DOREPLIFETIME_CONDITION_NOTIFY(UROPAttributeSetMonster, HealthRegain, COND_None, REPNOTIFY_Always);
}

void UROPAttributeSetMonster::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
    Super::PreAttributeChange(Attribute, NewValue);

    if (Attribute == GetGroggyGaugeAttribute())
    {
        NewValue = FMath::Clamp(NewValue, 0.f, GetMaxGroggyGauge());
    }
    else if (Attribute == GetMaxGroggyGaugeAttribute() || Attribute == GetHealthRegainAttribute())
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

void UROPAttributeSetMonster::OnRep_HealthRegain(const FGameplayAttributeData& OldValue)
{
    GAMEPLAYATTRIBUTE_REPNOTIFY(UROPAttributeSetMonster, HealthRegain, OldValue);
}
#pragma endregion

#pragma region[Health Regain]
void UROPAttributeSetMonster::SetupHealthRegain(const FROPMonsterRegainData& InRegainData)
{
    RegainData = InRegainData;

    UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
    if (nullptr == ASC || !ASC->IsOwnerActorAuthoritative() || HealthChangedHandle.IsValid() || RegainData.GainRatio <= 0.f)
    {
        return;
    }

    HealthChangedHandle = ASC->GetGameplayAttributeValueChangeDelegate(UROPAttributeSetCommon::GetHealthAttribute())
        .AddUObject(this, &ThisClass::HandleHealthChanged);
}

void UROPAttributeSetMonster::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
    const UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
    UWorld* World = GetWorld();
    if (nullptr == ASC || nullptr == World)
    {
        return;
    }

    const float MaxHealth = ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute());

    /* 죽으면 버린다 */
    if (Data.NewValue <= 0.f)
    {
        StopRegainRecovery();
        SetHealthRegain(0.f);
        return;
    }

    /* 회복 : 이미 찬 체력만큼은 되찾을 것이 없다 */
    const float MissingHealth = FMath::Max(MaxHealth - Data.NewValue, 0.f);
    const float LostHealth = Data.OldValue - Data.NewValue;
    if (LostHealth <= 0.f)
    {
        if (GetHealthRegain() > MissingHealth)
        {
            SetHealthRegain(MissingHealth);
        }
        return;
    }

    /* 맞음 : 남아 있던 리게인에 더 쌓고, 회복은 지연부터 다시 */
    const float OldRegain = GetHealthRegain();
    const float NewRegain = FMath::Min3(OldRegain + LostHealth * RegainData.GainRatio, MaxHealth * RegainData.MaxRatio, MissingHealth);
    SetHealthRegain(NewRegain);

    StopRegainRecovery();
    if (RegainData.RecoverDelay > 0.f)
    {
        World->GetTimerManager().SetTimer(RegainRecoveryDelayHandle, this, &ThisClass::BeginRegainRecovery, RegainData.RecoverDelay, false);
    }
    else
    {
        BeginRegainRecovery();
    }

    if (CVarROPDebugMonsterRegain.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("MonsterRegain add : %s lost %.1f, regain %.1f -> %.1f, health %.1f / %.1f"),
            *GetNameSafe(ASC->GetAvatarActor()), LostHealth, OldRegain, NewRegain, Data.NewValue, MaxHealth);
    }
}

void UROPAttributeSetMonster::BeginRegainRecovery()
{
    UWorld* World = GetWorld();
    if (nullptr == World || GetHealthRegain() <= 0.f || RegainData.RecoverRatePerSecond <= 0.f)
    {
        return;
    }

    World->GetTimerManager().SetTimer(RegainRecoveryTickHandle, this, &ThisClass::TickRegainRecovery, RegainRecoveryInterval, true);

    if (CVarROPDebugMonsterRegain.GetValueOnGameThread() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("MonsterRegain recover start : %s regain %.1f"), *GetNameSafe(GetOwningActor()), GetHealthRegain());
    }
}

void UROPAttributeSetMonster::TickRegainRecovery()
{
    UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
    if (nullptr == ASC)
    {
        StopRegainRecovery();
        return;
    }

    /* 리게인이 체력으로 옮겨 간다. 다 쓰면 멈춘다 */
    const FGameplayAttribute HealthAttribute = UROPAttributeSetCommon::GetHealthAttribute();
    const float MaxHealth = ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute());
    const float Amount = FMath::Min(MaxHealth * RegainData.RecoverRatePerSecond * RegainRecoveryInterval, GetHealthRegain());

    SetHealthRegain(GetHealthRegain() - Amount);
    ASC->SetNumericAttributeBase(HealthAttribute, ASC->GetNumericAttributeBase(HealthAttribute) + Amount);

    if (GetHealthRegain() <= 0.f)
    {
        StopRegainRecovery();

        if (CVarROPDebugMonsterRegain.GetValueOnGameThread() >= 1)
        {
            UE_LOG(LogROPAbility, Log, TEXT("MonsterRegain recover end : %s health %.1f / %.1f"),
                *GetNameSafe(ASC->GetAvatarActor()), ASC->GetNumericAttribute(HealthAttribute), MaxHealth);
        }
    }
}

void UROPAttributeSetMonster::StopRegainRecovery()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(RegainRecoveryDelayHandle);
        World->GetTimerManager().ClearTimer(RegainRecoveryTickHandle);
    }
}
#pragma endregion
