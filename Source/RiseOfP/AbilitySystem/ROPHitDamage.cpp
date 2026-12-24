#include "AbilitySystem/ROPHitDamage.h"
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Defines/ROPHitResult.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>

#include <GameplayEffect.h>
#include <HAL/IConsoleManager.h>

float ROPHitDamage::CalculateHitDamage(const FROPHitAttackPower& AttackPower, const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow)
{
    const AActor* Target = HitResult.Target.Get();
    if (nullptr == Target)
    {
        return 0.0f;
    }

    // 히트 데이터 배율 (행이 없으면 물리 1배, 속성은 타입이 있을 때만)
    const float PhysicalRatio = SkillHitRow ? SkillHitRow->PhysicalDamageRatio : 1.0f;
    const float ElementRatio = (SkillHitRow && SkillHitRow->ElementDamageType.IsValid()) ? SkillHitRow->ElementDamageRatio : 0.0f;

    // 부위 배율
    float HitZoneMultiplier = 1.0f;
    if (const UROPHurtboxComponent* Hurtbox = Target->FindComponentByClass<UROPHurtboxComponent>())
    {
        HitZoneMultiplier = Hurtbox->ResolveHitZone(HitResult.HitBone).DamageMultiplier;
    }

    // 임시 계산식 : (물리 공격력 x 물리 배율 + 속성 공격력 x 속성 배율) x 부위 배율
    const float PhysicalDamage = AttackPower.Physical * PhysicalRatio;
    const float ElementDamage = AttackPower.Element * ElementRatio;
    const float Damage = (PhysicalDamage + ElementDamage) * HitZoneMultiplier;

    // 디버그 로그 (ROP.Debug.HitTrace 1 이상)
    static const IConsoleVariable* HitTraceDebugCVar = IConsoleManager::Get().FindConsoleVariable(TEXT("ROP.Debug.HitTrace"));
    if (HitTraceDebugCVar && HitTraceDebugCVar->GetInt() >= 1)
    {
        UE_LOG(LogROPAbility, Log, TEXT("HitDamage : %s -> %s (Bone : %s, HitZone : %s, (Physical : %.1f x %.3f + Element : %.1f x %.3f) x HitZone : %.2f = Damage : %.1f)"),
            *GetNameSafe(HitResult.Attacker.Get()), *GetNameSafe(Target), *HitResult.HitBone.ToString(), *HitResult.HitZoneTag.ToString(),
            AttackPower.Physical, PhysicalRatio, AttackPower.Element, ElementRatio, HitZoneMultiplier, Damage);
    }

    return Damage;
}

void ROPHitDamage::SetDamageToSpec(FGameplayEffectSpec& Spec, float Damage, const FROPSkillHitRow* SkillHitRow)
{
    Spec.SetSetByCallerMagnitude(ROPGameplayTags::Data_Damage, Damage);

    if (nullptr == SkillHitRow)
    {
        return;
    }

    // 데미지 타입 태그 -> 사망 이벤트의 InstigatorTags로 전달됨
    if (SkillHitRow->PhysicalDamageType.IsValid())
    {
        Spec.AddDynamicAssetTag(SkillHitRow->PhysicalDamageType);
    }

    if (SkillHitRow->ElementDamageType.IsValid())
    {
        Spec.AddDynamicAssetTag(SkillHitRow->ElementDamageType);
    }
}