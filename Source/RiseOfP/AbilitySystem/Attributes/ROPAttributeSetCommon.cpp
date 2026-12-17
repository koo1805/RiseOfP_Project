// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAttributeSetCommon.h"
#include <Net/UnrealNetwork.h>
#include <GameplayEffectExtension.h>
#include <AbilitySystemBlueprintLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AbilitySystem/Subsystem/ROPDamageEventSubsystem.h>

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

        /* 쓰러졌거나 죽은 뒤에는 피해를 받지 않는다 */
        if (Damage > 0.f && !IsDownedOrDead())
        {
            SetHealth(FMath::Clamp(GetHealth() - Damage, 0.f, GetMaxHealth()));
            BroadcastDamageApplied(Data, Damage);

            if (GetHealth() <= 0.f)
            {
                SendHealthDepletedEvent(Data, Damage);
            }
        }
    }
    else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
    {
        SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));

        /* 피해 경로가 아닌 GE가 Health를 직접 0으로 만든 경우 (즉사 GE 등) */
        if (GetHealth() <= 0.f && !IsDownedOrDead())
        {
            SendHealthDepletedEvent(Data, FMath::Abs(Data.EvaluatedData.Magnitude));
        }
    }
}
#pragma endregion

#pragma region[Health Depleted]
bool UROPAttributeSetCommon::IsDownedOrDead() const
{
    const UAbilitySystemComponent* OwnerASC = GetOwningAbilitySystemComponent();
    if (!IsValid(OwnerASC))
    {
        return false;
    }

    return OwnerASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed)
        || OwnerASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead);
}

void UROPAttributeSetCommon::SendHealthDepletedEvent(const FGameplayEffectModCallbackData& Data, float Damage) const
{
    const FGameplayEffectContextHandle& ContextHandle = Data.EffectSpec.GetContext();

    FGameplayEventData EventData;
    EventData.EventTag = ROPGameplayTags::Event_Character_Health_Depleted;
    EventData.Instigator = ContextHandle.GetOriginalInstigator();      // 피해를 준 쪽 (ASC 소유 액터)
    EventData.Target = Data.Target.GetAvatarActor();                     // 쓰러진 캐릭터
    EventData.OptionalObject = ContextHandle.GetEffectCauser();          // 피해를 낸 것 (무기, 투사체 등)
    EventData.ContextHandle = ContextHandle;
    EventData.EventMagnitude = Damage;                                   // 마지막 피해량
    Data.EffectSpec.GetAllAssetTags(EventData.InstigatorTags);           // 피해 GE의 태그 (피해 종류 구분용)

    /* 같은 프레임에 피해가 여러 번 들어와도 체력 0 처리 어빌리티는 이미 실행 중이라 다시 발동하지 않는다.
       어빌리티가 State.Downed / State.Dead를 붙인 뒤로는 IsDownedOrDead()에서 걸러진다 */
    UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetOwningActor(), ROPGameplayTags::Event_Character_Health_Depleted, EventData);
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

#pragma region[Damage Event]
void UROPAttributeSetCommon::BroadcastDamageApplied(const FGameplayEffectModCallbackData& Data, float Damage) const
{
    UWorld* World = GetWorld();
    UROPDamageEventSubsystem* DamageEventSubsystem = World ? World->GetSubsystem<UROPDamageEventSubsystem>() : nullptr;
    if (nullptr == DamageEventSubsystem)
    {
        return;
    }

    const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();

    FROPDamageEvent DamageEvent;
    DamageEvent.Target = Data.Target.GetAvatarActor();
    DamageEvent.Instigator = Context.GetOriginalInstigator();
    DamageEvent.Causer = Context.GetEffectCauser();
    DamageEvent.Damage = Damage;
    DamageEvent.EffectContext = Context;

    DamageEventSubsystem->BroadcastDamageApplied(DamageEvent);
}
#pragma endregion
