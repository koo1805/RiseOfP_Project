// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <GameplayTagContainer.h>
#include "ROPMonsterSkillData.generated.h"

/**
 * 몬스터 스킬 데이터 (스킬 하나 = 에셋 하나). 원작 ContentInfo/InfoAsset/SkillInfo.json의 행 하나에 대응한다.
 *
 * AI가 "언제, 어디서 이 스킬을 쓸 수 있는지"를 판단하는 데이터만 갖는다.
 * 몽타주와 콤보 연결은 액션 그룹(UROPActionGroupData)이 갖고, ActionName으로 이어진다.
 *
 *  - BT Use Skill 노드의 후보가 이 에셋을 가리킨다 (가중치는 노드에, 원작 BTask_SetSkillList와 같음).
 *  - 몬스터 콤보 어빌리티 발동 이벤트의 OptionalObject로 넘어간다.
 *  - 쿨타임 실행 상태는 몬스터의 UROPMonsterSkillComponent가 갖는다.
 *
 * 위치·이름 규칙 : /Game/Data/MonsterSkill/<액션 그룹>/DA_Skill_<원작 스킬 코드> (Scripts/create_monster_skill_data.py)
 */
UCLASS(BlueprintType)
class RISEOFP_API UROPMonsterSkillData : public UPrimaryDataAsset
{
    GENERATED_BODY()

public:
    /* 대상이 이 스킬의 사용 거리·각도 안에 있는지 */
    bool IsTargetInRange(const FVector& SelfLocation, const FRotator& SelfRotation, const FVector& TargetLocation) const;

#if WITH_EDITOR
    virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

public:
    /* 원작 스킬 코드 이름 (참고용, 예: Carcass_Normal_M_RM_Skill_02_01) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill")
    FName OriginalCodeName;

    /* 시작 동작 이름 (액션 그룹 ActionMontages의 키). 몽타주·콤보 연결은 액션 그룹에서 찾는다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill")
    FName ActionName;

    /* 시작 동작 몽타주를 이 섹션부터 재생한다 (원작 _start_section, 예: Start). 비우면 처음부터.
       몽타주 앞부분에 소리와 FX가 없는 준비 자세가 들어 있는 스킬은 이 값으로 건너뛴다.
       콤보 연결로 넘어온 동작에는 쓰지 않는다 (연결의 StartSection을 쓴다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Skill")
    FName StartSection;

    /* 사용 가능 거리(cm, 수평) 최소 / 최대 (원작 _skill_dist_min / max). 최대 0이면 제한 없음 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Range", meta = (ClampMin = "0"))
    float DistanceMin = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Range", meta = (ClampMin = "0"))
    float DistanceMax = 0.f;

    /* 이 거리까지 다가가서 쓴다 (원작 _skill_approach_dist_max, 아직 사용하지 않음) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Range", meta = (ClampMin = "0"))
    float ApproachDistance = 0.f;

    /*
     * 사용 가능 각도 (원작 _skill_range_angle_start / end). 몬스터 정면 0도에서 시계 방향 0~360,
     * Start에서 시계 방향으로 End까지 (300 -> 60 = 정면 좌우 60도). 같으면 방향 제한 없음.
     * 그림은 UROPGameplayFunctionLibrary::IsTargetInRange 주석 참고.
     */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Range", meta = (ClampMin = "0", ClampMax = "360"))
    float AngleStart = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Range", meta = (ClampMin = "0", ClampMax = "360"))
    float AngleEnd = 0.f;

    /* 원작 _skill_rotate_angle (의미 추정 : 이 각도 밖이면 먼저 돈다. 아직 사용하지 않음) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Range", meta = (ClampMin = "0", ClampMax = "360"))
    float RotateAngle = 0.f;

    /* 쿨타임(초) 최소 / 최대 : 쓸 때마다 이 범위에서 무작위 (원작 _cooltime_min / max) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0"))
    float CooldownMin = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0"))
    float CooldownMax = 0.f;

    /* 처음 쓸 수 있을 때까지의 시간(초) 최소 / 최대 (원작 _init_cooltime_min / max). 몬스터가 이 스킬을 처음 검사할 때부터 잰다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0"))
    float InitialCooldownMin = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0"))
    float InitialCooldownMax = 0.f;

    /* 그룹 쿨타임 : 같은 그룹 스킬을 쓰면 그룹 전체가 이 시간 동안 못 쓴다 (원작 _skill_group_code_name, _skill_group_cooltime_min / max) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown")
    FName SkillGroup;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0"))
    float GroupCooldownMin = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0"))
    float GroupCooldownMax = 0.f;

    /* 전역 쿨타임 사용 (원작 _use_global_cooltime, 의미 추정 : 이 스킬은 전역 쿨타임을 확인하고, 쓰면 전역 쿨타임을 건다) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown")
    bool bUseGlobalCooldown = false;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0", EditCondition = "bUseGlobalCooldown"))
    float GlobalCooldownMin = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cooldown", meta = (ClampMin = "0", EditCondition = "bUseGlobalCooldown"))
    float GlobalCooldownMax = 0.f;

    // 이 스킬을 쓰는 동안 붙는 상태 태그 (State.SuperArmor, State.Immune.* 등)
    // 몬스터 콤보 어빌리티가 스킬 시작/연결/종료 때 붙이고 제거 (서버) -> 주로 보스 페이즈 전환/대기술
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "HitReaction", meta = (Categories = "State"))
    FGameplayTagContainer ImmuneTags;
};
