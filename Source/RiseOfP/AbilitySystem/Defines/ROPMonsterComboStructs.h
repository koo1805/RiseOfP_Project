// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include "ROPMonsterComboStructs.generated.h"

class UROPMonsterSkillData;

/**
 * 몬스터 콤보 연결의 "타격 결과" 조건 종류 (원작 ELAIDamageType, 연결 노티파이의 HitDamageType).
 * 뜻은 원작 이름으로 본 추정이다 (원작 코드 없음).
 */
UENUM(BlueprintType)
enum class EROPMonsterLinkHitType : uint8
{
    /* E_ONLY_HITACTION : 대상에게 피격 동작이 났을 때만으로 추정. 원작 열거형의 기본값 (연결 노티파이에 값이 안 적혀 있으면 이 값) */
    OnlyHitAction,
    /* E_NONE : 닿지 않음(빗나감)으로 추정 */
    None,
    /* E_ALL : 맞았든 막혔든 닿기만 하면 */
    All,
    /* E_ONLY_DAMAGE : 실제로 피해가 들어감 */
    OnlyDamage,
    /* E_PERPECT_GUARD (원작 철자) : 퍼펙트 가드에 막힘 */
    PerfectGuard,
};

/**
 * 몬스터 콤보 연결의 확장 데이터 (FROPComboLink::Extension에 넣는다).
 * 원작 LAnimNotifyState_NPCSkillLink의 SkillLinkOverride에 대응한다.
 *
 * 구간이 열렸을 때 대상과의 거리·각도가 맞으면 확률을 한 번 굴려 이 연결로 넘어갈지 정한다 (UROPGA_MonsterComboAttack).
 * 조건은 "도착 스킬"이 아니라 "이 연결"의 것이다 : 같은 스킬로 넘어가도 어디서 넘어가느냐에 따라 값이 다르다.
 */
USTRUCT(BlueprintType)
struct FROPMonsterComboLinkExtension : public FROPComboLinkExtension
{
    GENERATED_BODY()

    /* 넘어갈 스킬 (원작 UseSkillId). 연결의 NextAction은 이 스킬의 ActionName과 같아야 한다.
       넘어가면 어빌리티의 현재 스킬이 이 스킬로 바뀐다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    TObjectPtr<UROPMonsterSkillData> NextSkill;

    /* 이 연결을 사용하려면 소유자가 모두 보유해야 하는 상태 태그. 비어 있으면 제한 없음 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "State"))
    FGameplayTagContainer RequiredOwnerTags;

    /* 이 연결을 사용하려면 공격 대상이 모두 보유해야 하는 상태 태그. 비어 있으면 제한 없음 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "State"))
    FGameplayTagContainer RequiredTargetTags;

    /* NextSkill이 쿨타임 중이면 이 연결로 넘어가지 않는다 (원작 ConditionCooltime).
       스킬·그룹 쿨타임만 본다. 전역 쿨타임은 보지 않는다 (콤보 도중에는 시작 스킬이 건 전역 쿨타임이 늘 걸려 있다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    bool bCheckNextSkillCooldown = false;

    /* 넘어갈 때 NextSkill의 쿨타임을 건다 (원작 LinkSkillUseCooltime).
       스킬·그룹 쿨타임만 건다. 전역 쿨타임은 걸지 않는다. 스킬 사용 횟수도 올리지 않는다 (횟수는 BT가 시작한 스킬만 센다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    bool bApplyNextSkillCooldown = false;

    /* 대상까지 거리(cm, 수평) 최소 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (ClampMin = "0"))
    float DistanceMin = 0.f;

    /* 대상까지 거리(cm, 수평) 최대. 0이면 제한 없음 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (ClampMin = "0"))
    float DistanceMax = 0.f;

    /* 대상 방향 각도 범위(도). 몬스터 정면 0도에서 시계 방향 0~360, Start에서 시계 방향으로 End까지.
       (300 -> 60 = 정면 좌우 60도) 같으면 방향 제한 없음. 그림은 UROPGameplayFunctionLibrary::IsTargetInRange 주석 참고 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "360"))
    float AngleStart = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "360"))
    float AngleEnd = 0.f;

    /* 거리·각도가 맞을 때 실제로 넘어갈 확률(%) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (ClampMin = "0", ClampMax = "100"))
    float Chance = 100.f;

    /* 이 스킬의 공격이 대상에게 닿은 결과를 조건으로 본다 (원작 ConditionHitTarget). 꺼져 있으면 HitType은 쓰지 않는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    bool bConditionHitTarget = false;

    /* 어떤 결과일 때 넘어가는지 (원작 HitDamageType) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bConditionHitTarget"))
    EROPMonsterLinkHitType HitType = EROPMonsterLinkHitType::OnlyHitAction;

    /* 이 히트 데이터 행의 타격만 조건으로 본다 (원작 HitTargetActionEventAlias).
       None이면 이 동작의 근접 타격 모두. 투사체는 행을 지정했을 때만 본다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (EditCondition = "bConditionHitTarget", GetOptions = "ROPSkillHitSettings.GetSkillHitRowNameOptions"))
    FName HitRowName;

public:
    /* 대상이 이 연결의 거리·각도 안에 있는지 (확률 제외) */
    bool IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation) const;

    /* 확률 굴림 (부를 때마다 새로 굴린다. 한 번만 굴리고 기억하는 것은 쓰는 쪽이 한다) */
    bool RollChance() const;
};
