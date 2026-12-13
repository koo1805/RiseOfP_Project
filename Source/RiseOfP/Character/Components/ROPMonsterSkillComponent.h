// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include "ROPMonsterSkillComponent.generated.h"

class UROPMonsterSkillData;

/**
 * 몬스터 스킬 쿨타임 상태 (서버, 복제 안 함)
 *
 * 스킬 데이터(UROPMonsterSkillData)의 쿨타임 값으로 "다음에 쓸 수 있는 시각"을 기억한다.
 *  - 스킬별 : 쓸 때 CooldownMin~Max 무작위. 처음 검사할 때 InitialCooldownMin~Max만큼 기다리게 한다.
 *  - 그룹별 : SkillGroup이 같은 스킬을 쓰면 그룹 전체에 GroupCooldownMin~Max.
 *  - 전역   : bUseGlobalCooldown인 스킬만 확인하고 건다 (GlobalCooldownMin~Max).
 * BT Use Skill 노드가 후보를 고를 때 IsSkillReady로 거르고, 몬스터 콤보 어빌리티가 발동할 때 StartCooldown을 부른다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPMonsterSkillComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPMonsterSkillComponent();

public:
    /* 지금 쓸 수 있는지 (스킬·그룹·전역 쿨타임). */
    bool IsSkillReady(const UROPMonsterSkillData* Skill) const;

    /* 글쿨 체크 */
    bool IsSkillGlobalReady() const;

    /* 초기 쿨타임 시작 */
    void InitializedSkillCooldown(const UROPMonsterSkillData* Skill);

    /* 스킬을 썼다 : 스킬·그룹·전역 쿨타임 시작 */
    void StartCooldown(const UROPMonsterSkillData* Skill);

    /* BT에서 임시 글로벌 쿨타임 설정 */
    void SetGlobalCooldown(float Min, float Max);

    /* 남은 쿨타임(초, 스킬·그룹·전역 중 가장 긴 것). 디버그용 */
    float GetRemainingCooldown(const UROPMonsterSkillData* Skill) const;

    /* 모든 쿨타임 초기화 (전투 리셋 등) */
    void ResetCooldowns();

    /* 스킬 사용 가능한지 조건 검사 */
    bool CanUseSkill(
        const struct FROPSkillCandidate* Candidate,
        const AActor* Target,
        const float NewMinLocation = 0.0f,
        const float NewMaxLocation = 0.0f
    ) const;

private:
    double GetNow() const;

private:
    /* 스킬별 다음 사용 가능 시각 (월드 시간) */
    TMap<TWeakObjectPtr<const UROPMonsterSkillData>, double> SkillReadyTimes;

    /* 그룹별 다음 사용 가능 시각 */
    TMap<FName, double> GroupReadyTimes;

    /* 전역 다음 사용 가능 시각 */
    double GlobalReadyTime = 0.0;
};
