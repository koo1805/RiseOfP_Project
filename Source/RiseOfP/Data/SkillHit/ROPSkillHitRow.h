#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include <GameplayTagContainer.h>
#include <Templates/SubclassOf.h>
#include <Character/Defines/ROPHitEnums.h>
#include "ROPSkillHitRow.generated.h"

class UGameplayEffect;

// 히트 데이터 테이블 행
USTRUCT(BlueprintType)
struct RISEOFP_API FROPSkillHitRow : public FTableRowBase
{
    GENERATED_BODY()

#pragma region[Target]
public:
    // 맞힐 수 있는 대상
    // 히트 태스크는 상대 팀을 맞힐 수 있는 종류(Enemy/All/AllAndSelf)만 판정 -> 나머지는 구간만 열고 판정 안 함
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Target")
    EROPHitHostileType HostileType = EROPHitHostileType::Enemy;
#pragma endregion

#pragma region[Damage]
public:
    // 물리 데미지 타입
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (Categories = "Damage.Type.Physical"))
    FGameplayTag PhysicalDamageType;

    // 물리 데미지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
    float PhysicalDamageRatio = 1.0f;

    // 속성 데미지 타입
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (Categories = "Damage.Type.Element"))
    FGameplayTag ElementDamageType;

    // 속성 데미지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
    float ElementDamageRatio = 1.0f;

    // 그로기 게이지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
    float GroggyDamageRatio = 0.0f;

    // 강인도(경직 저항) 데미지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Damage", meta = (ClampMin = "0.0"))
    float ToughDamageRatio = 1.0f;
#pragma endregion

#pragma region[Reaction]
public:
    // 피격 방향 기준
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
    EROPHitDirectionBasis HitDirectionBasis = EROPHitDirectionBasis::Attacker;

    // 피격 모션
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction")
    EROPHitMotionType HitMotionType = EROPHitMotionType::Hit;

    // 피격 모션 길이
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction", meta = (ClampMin = "0.0", Units = "s"))
    float HitAnimDuration = 0.0f;

    // 넉백 거리
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction", meta = (Units = "cm"))
    float KnockbackDistance = 0.0f;

    // 넉백 시간
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction", meta = (ClampMin = "0.0", Units = "s"))
    float KnockbackDuration = 0.0f;

    // 넉백 거리 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction", meta = (ClampMin = "0.0"))
    float KnockbackScale = 1.0f;

    // 역경직 : 때린 쪽이 멈추는 시간과 재생 속도
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction|HitStop", meta = (ClampMin = "0.0", Units = "s"))
    float AttackerHitStopDuration = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction|HitStop", meta = (ClampMin = "0.0"))
    float AttackerHitStopPlayRate = 0.0f;

    // 맞은 쪽이 멈추는 시간과 재생 속도
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction|HitStop", meta = (ClampMin = "0.0", Units = "s"))
    float DefenderHitStopDuration = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reaction|HitStop", meta = (ClampMin = "0.0"))
    float DefenderHitStopPlayRate = 0.0f;
#pragma endregion

#pragma region[Guard]
public:
    // 가드 깨는 공격
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard")
    bool bGuardBreakAttack = false;

    // 가드 관통 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = "0.0"))
    float GuardPenetrationRatio = 1.0f;

    // 가드시 스테미나 데미지 배율
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = "0.0"))
    float GuardStaminaDamageRatio = 1.0f;

    // 가드 넉백 거리와 시간
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard", meta = (Units = "cm"))
    float GuardKnockbackDistance = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = "0.0", Units = "s"))
    float GuardKnockbackDuration = 0.0f;

    // 막았을 때 가드 피격 종류 -> 가드 피격 몽타주
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard")
    EROPGuardAttackType GuardAttackType = EROPGuardAttackType::Normal;

    // 막았을 때 가드 피격이 끝나는 시간 (0이면 기본값)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard", meta = (ClampMin = "0.0", Units = "s"))
    float GuardHitDuration = 0.0f;

    // 어느 방향에서 맞아도 가드 가능 (가드 각도 무시)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard")
    bool bAllow360Guard = false;

    // 퓨리 공격 : 일반 가드로 막을 수 없음 (퍼펙트 가드는 가능)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard")
    bool bFuryAttack = false;

    // 회피 무적이어도 맞는지 (퓨리 공격 포함)
    bool ShouldIgnoreDodge() const { return bIgnoreDodge || bFuryAttack; }
#pragma endregion

#pragma region[Repulse]
public:
    // 튕김 방향, None이면 튕기지 않는 공격
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repulse")
    EROPRepulseDirection RepulseDirection = EROPRepulseDirection::None;

    // 단단한 대상 / 벽 / 가드한 대상에 튕기지 않음
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repulse")
    bool bIgnoreRepulseHit = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repulse")
    bool bIgnoreRepulseEnv = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Repulse")
    bool bIgnoreRepulseGuard = false;
#pragma endregion

#pragma region[Stamina]
public:
    // 스태미나 소모 배율 -> 무기 기준 소모량에 곱함
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
    float ConsumeStaminaRatio = 0.0f;
    
    // 스태미나 고정 소모량 -> 무기와 무관하게 더함
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stamina", meta = (ClampMin = "0.0"))
    float ConsumeStaminaPoint = 0.0f;
#pragma endregion

#pragma region[Fable]
public:
    // 공격 적중 시 페이블 획득 배율 (원작 _attack_gain_frenzy_point_ratio / 1000)
    // 0 = 페이블을 채우지 않음. 플레이어 공격(Hit_PC_*)과 동료 NPC만 값이 있음 (예: 세이버 NA1 0.5, 페이블 아츠 3.0)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fable", meta = (ClampMin = "0.0"))
    float FableGainRatio = 0.0f;
#pragma endregion

#pragma region[Guard Regain]
public:
    // 공격 적중 시 가드 리게인 회복 배율 (원작 _guard_regain_attack_heal_ratio / 1000)
    // 0 = 회복하지 않음. 무기의 GuardRegainAttackHeal에 곱한다 (예: 장검 NA1 0.986, 낙하 공격 3.0)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Guard Regain", meta = (ClampMin = "0.0"))
    float GuardRegainHealRatio = 0.0f;
#pragma endregion

#pragma region[Durability]
public:
    // 공격 적중 시 때린 무기의 내구도 소모 배율 (원작 _sharpness_reduce_value_ratio / 1000)
    // 무기로 직접 때리는 타격(원작 E_WEAPON)만 값이 있음. 투사체, 폭발, 리전암은 0
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0.0"))
    float DurabilityCostRatio = 0.0f;

    // 일반 가드로 막혔을 때 막은 쪽 무기의 내구도 소모 배율 (원작 _guard_sharpness_durability_ratio / 1000)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Durability", meta = (ClampMin = "0.0"))
    float GuardDurabilityCostRatio = 0.0f;
#pragma endregion

#pragma region[OnHit]
public:
    // 이 타격이 맞은 대상에게 거는 GE (예: 장미검 페이블의 장미 표식). 비우면 걸지 않음
    // 원작은 맞으면 대상에게 붙는 발사체(_hit_generate_prj_code_name)로 했던 것을 GE로 옮긴 칸
    // 스펙은 공격자 쪽에서 만든다 (Instigator = 공격자)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "OnHit")
    TSubclassOf<UGameplayEffect> OnHitTargetEffect;
#pragma endregion

#pragma region[HitFx]
public:
    // 피격 FX 세기 (원작 _hit_fx_level)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    EROPHitFxLevel HitFxLevel = EROPHitFxLevel::Medium;

    // 피격 FX 각도 (원작 _hit_fx_angle, 도). 베인 방향을 나타내는 값으로 추정
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    float HitFxAngle = 0.0f;

    // 피격 FX를 내지 않음 (원작 _ignore_hit_fx)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "HitFx")
    bool bIgnoreHitFx = false;
#pragma endregion

#pragma region[Ignore]
public:
    // 회피 중이어도 적중
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreDodge = false;

    // 가드 무시
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreGuard = false;

    // 퍼펙트 가드 무시
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnorePerfectGuard = false;

    // 패리 무시
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreParry = false;

    // 슈퍼아머 무시
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreSuperArmor = false;

    // 무적 무시
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreInvincible = false;

    // 잡힌 대상 무시
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreGrabbed = false;

    // 플레이어 / NPC는 맞히지 않음
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnorePlayer = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ignore")
    bool bIgnoreNPC = false;

#pragma endregion
};