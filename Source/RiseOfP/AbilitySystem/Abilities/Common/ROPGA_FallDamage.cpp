// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPGA_FallDamage.h"
#include <AbilitySystemComponent.h>
#include <GameplayEffect.h>
#include <Engine/DataTable.h>
#include <Data/Fall/ROPFallStructs.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <AbilitySystem/Attributes/ROPAttributeSetCommon.h>
#include <AbilitySystem/Defines/ROPComboNetDebug.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

bool UROPGA_FallDamage::IsFallingDebugEnabled()
{
    static const IConsoleVariable* FallingCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.Falling"));
    return FallingCVar && FallingCVar->GetInt() != 0;
}

UROPGA_FallDamage::UROPGA_FallDamage()
{
    /* 높이 판정과 피해는 서버에서만 한다 */
    NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

    /* 서버의 이동 컴포넌트 / 캐릭터가 보내는 이벤트로 발동 */
    FAbilityTriggerData LandedTrigger;
    LandedTrigger.TriggerTag = ROPGameplayTags::Event_Character_Movement_Landed;
    LandedTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(LandedTrigger);

    FAbilityTriggerData FellOutTrigger;
    FellOutTrigger.TriggerTag = ROPGameplayTags::Event_Character_Movement_FellOut;
    FellOutTrigger.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
    AbilityTriggers.Add(FellOutTrigger);

    SetAssetTags(FGameplayTagContainer(ROPGameplayTags::Ability_Reaction_FallDamage));

    /* 기절·사망 중에는 피해를 받지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Dead);
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Downed);

    /* 비무장 구역(호텔)에서는 떨어져도 피해가 없다. 낙사도 자리만 되돌리고 기절시키지 않는다 */
    ActivationBlockedTags.AddTag(ROPGameplayTags::State_Peace);
}

bool UROPGA_FallDamage::ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const
{
    if (!Super::ShouldAbilityRespondToEvent(ActorInfo, Payload))
    {
        return false;
    }

    if (RequiredActionName.IsNone())
    {
        return true;
    }

    const UROPActionGroupComponent* ActionGroupComponent = UROPGameplayFunctionLibrary::GetActionGroupComponent(ActorInfo ? ActorInfo->AvatarActor.Get() : nullptr);
    return ActionGroupComponent && ActionGroupComponent->GetMontage(RequiredActionName) != nullptr;
}

void UROPGA_FallDamage::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
    Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

    if (!IsActive() || !HasAuthority(&ActivationInfo) || !TriggerEventData)
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
        return;
    }

    FGameplayTagContainer DamageTypeTags;
    DamageTypeTags.AddTag(ROPGameplayTags::Damage_Type_Fall);

    float DamageRatio = 0.f;
    float FallHeight = 0.f;

    if (TriggerEventData->EventTag.MatchesTagExact(ROPGameplayTags::Event_Character_Movement_FellOut))
    {
        /* 낙사 */
        DamageRatio = FellOutDamageRatio;
        DamageTypeTags.AddTag(ROPGameplayTags::Damage_Type_Fall_OutOfWorld);
    }
    else
    {
        /* 착지 : 서버의 이동 컴포넌트가 잰 높이 */
        FallHeight = FMath::Max(0.f, TriggerEventData->EventMagnitude);
        DamageRatio = FindDamageRatio(FallHeight);

        if (FallHeight >= HeavyFallHeight)
        {
            DamageTypeTags.AddTag(ROPGameplayTags::Damage_Type_Fall_Heavy);
        }
    }

    if (IsFallingDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | FallDamage event=%s height=%.1f ratio=%.2f"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()),
            *TriggerEventData->EventTag.ToString(), FallHeight, DamageRatio);
    }

    if (DamageRatio > 0.f)
    {
        ApplyFallDamage(DamageRatio, DamageTypeTags);
    }

    /* 피해로 기절 Ability가 발동해도 이 Ability는 영향받지 않는다 (끊는 대상이 아니다) */
    if (IsActive())
    {
        EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
    }
}

float UROPGA_FallDamage::FindDamageRatio(float FallHeight) const
{
    if (!FallDamageTable)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("FallDamage : FallDamageTable is not set (%s)"), *GetNameSafe(GetClass()));
        return 0.f;
    }

    /* 원작 테이블은 1 m 단위의 행이다. 사이 값은 보간하지 않고 아래 행을 쓴다 (원작 값이면 7 m 미만은 피해 없음) */
    float DamageRatio = 0.f;
    float BestHeight = -1.f;

    FallDamageTable->ForeachRow<FROPFallDamageRow>(TEXT("UROPGA_FallDamage::FindDamageRatio"),
        [FallHeight, &DamageRatio, &BestHeight](const FName& RowName, const FROPFallDamageRow& Row)
        {
            if (Row.Height <= FallHeight && Row.Height > BestHeight)
            {
                BestHeight = Row.Height;
                DamageRatio = Row.DamageRatio;
            }
        });

    return DamageRatio;
}

void UROPGA_FallDamage::ApplyFallDamage(float DamageRatio, const FGameplayTagContainer& DamageTypeTags)
{
    UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
    if (!ASC)
    {
        return;
    }

    if (!FallDamageEffectClass)
    {
        UE_LOG(LogROPAbility, Warning, TEXT("FallDamage : FallDamageEffectClass is not set (%s)"), *GetNameSafe(GetClass()));
        return;
    }

    const float MaxHealth = ASC->GetNumericAttribute(UROPAttributeSetCommon::GetMaxHealthAttribute());
    const float Damage = MaxHealth * DamageRatio;
    if (Damage <= 0.f)
    {
        return;
    }

    const FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(FallDamageEffectClass, GetAbilityLevel());
    if (!SpecHandle.IsValid())
    {
        return;
    }

    SpecHandle.Data->SetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, Damage);
    SpecHandle.Data->AppendDynamicAssetTags(DamageTypeTags);

    ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());

    if (IsFallingDebugEnabled())
    {
        UE_LOG(LogROPAbility, Log, TEXT("Falling %s | FallDamage applied damage=%.1f (max health %.1f) health=%.1f"), *ROPComboNetDebug::Describe(GetAvatarActorFromActorInfo()),
            Damage, MaxHealth, ASC->GetNumericAttribute(UROPAttributeSetCommon::GetHealthAttribute()));
    }
}
