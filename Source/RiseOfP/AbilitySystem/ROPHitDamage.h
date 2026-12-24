#pragma once

#include <CoreMinimal.h>

// 전방 선언
struct FGameplayEffectSpec;
struct FROPHitResult;
struct FROPSkillHitRow;

// 데미지 계산에 쓰는 공격 쪽 값 -> 근접은 맞은 순간, 투사체는 발사 순간의 값
struct FROPHitAttackPower
{
    // 물리 공격력
    float Physical = 0.0f;

    // 속성 공격력 (근접은 아직 0)
    float Element = 0.0f;
};

// 근접 / 투사체 공용 데미지 계산 (서버)
namespace ROPHitDamage
{
    // 데미지 계산식 -> 식을 바꿀 때는 이 함수만 고침
    RISEOFP_API float CalculateHitDamage(const FROPHitAttackPower& AttackPower, const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // 데미지 값과 데미지 타입 태그를 스펙에 넣음
    RISEOFP_API void SetDamageToSpec(FGameplayEffectSpec& Spec, float Damage, const FROPSkillHitRow* SkillHitRow);
}