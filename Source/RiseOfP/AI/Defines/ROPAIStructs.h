// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AI/Defines/ROPAIEnums.h>
#include <GameplayTagContainer.h>
#include <BehaviorTree/BehaviorTreeTypes.h>
#include "ROPAIStructs.generated.h"

class UAnimMontage;
class UROPMonsterSkillData;

/** Use Skill 후보 하나 (원작 BTask_SetSkillList의 항목). 사용 거리·각도·쿨타임은 스킬 데이터에 있다 */
USTRUCT(BlueprintType)
struct FROPSkillCandidate
{
    GENERATED_BODY()

    /* 스킬 데이터 (/Game/Data/MonsterSkill/<액션 그룹>/DA_Skill_<원작 스킬 코드>) */
    UPROPERTY(EditAnywhere, Category = "Skill")
    TObjectPtr<UROPMonsterSkillData> Skill;

    /* 뽑힐 가중치 (원작 SetSkillList의 비율, 예: 40 / 40 / 20) */
    UPROPERTY(EditAnywhere, Category = "Skill", meta = (ClampMin = "0"))
    float Weight = 1.f;
};

/** 후보 목록 하나 (스킬 세트 Lists의 값, TMap Value 감싸기 용도) */
USTRUCT(BlueprintType)
struct FROPSkillCandidateList
{
    GENERATED_BODY()

    /* 후보 (위에서부터의 순서는 의미 없음, 가중치로 뽑는다) */
    UPROPERTY(EditAnywhere, Category = "Skill")
    TArray<FROPSkillCandidate> Candidates;
};

/**
 * 스킬을 쓸 때 쿨타임을 어떻게 다룰지 (원작 BTask_UseSkill의 플래그 4개).
 * BT Use Skill 노드가 갖고 있다가 몬스터 스킬 컴포넌트에 넘긴다. 기본값은 전부 켜짐 (원작도 끌 때만 값을 적는다).
 * 전역 쿨타임 두 항목은 스킬 데이터의 bUseGlobalCooldown이 켜진 스킬에만 해당한다.
 */
USTRUCT(BlueprintType)
struct FROPSkillUseOptions
{
    GENERATED_BODY()

    /* 스킬·그룹 쿨타임이 끝났는지 확인한다 (원작 bCheckCoolTime) */
    UPROPERTY(EditAnywhere, Category = "Cooldown")
    bool bCheckCooldown = true;

    /* 쓰면 스킬·그룹 쿨타임을 건다 (원작 bUseSkillCoolTime) */
    UPROPERTY(EditAnywhere, Category = "Cooldown")
    bool bApplyCooldown = true;

    /* 전역 쿨타임이 끝났는지 확인한다 (원작 bCheckGlobalCoolTime) */
    UPROPERTY(EditAnywhere, Category = "Cooldown")
    bool bCheckGlobalCooldown = true;

    /* 쓰면 전역 쿨타임을 건다 (원작 bUseGlobalCoolTime) */
    UPROPERTY(EditAnywhere, Category = "Cooldown")
    bool bApplyGlobalCooldown = true;
};

/** 스킬 테이블의 값 : 스킬 하나의 실행 상태 */
USTRUCT()
struct FROPMonsterSkillRuntime
{
    GENERATED_BODY()

    /* 스킬 데이터 (테이블이 살아 있는 동안 에셋을 붙잡는다) */
    UPROPERTY()
    TObjectPtr<const UROPMonsterSkillData> Data;

    /* 다음 사용 가능 시각 (월드 시간) */
    double ReadyTime = 0.0;
};

/* AI 내비 이동 요청 (몽타주 노티파이 UseNavi가 채워서 StartAINavi에 넘긴다, 서버 전용) */
struct FROPAINaviRequest
{
    /* 이 액터를 따라간다 (비어 있으면 GoalLocation으로) */
    TWeakObjectPtr<AActor> GoalActor;

    /* 고정 목적지 */
    FVector GoalLocation = FVector::ZeroVector;

    /* 바라볼 액터 (비어 있으면 이동 방향) */
    TWeakObjectPtr<AActor> FocusActor;

    /* 이동 속도 (cm/s, 0 = 이동 없이 회전만) */
    float MoveSpeed = 0.f;

    /* 회전 속도 (도/초, 0 = 원래 RotationRate) */
    float TurnSpeed = 0.f;

    /* 도착 반경 */
    float AcceptanceRadius = 0.f;
};

/*
* 블랙보드 값 정보
*/
USTRUCT(BlueprintType)
struct FROPBlackboardValue
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere)
    EROPBBType Type = EROPBBType::Bool;

    UPROPERTY(EditAnywhere)
    FBlackboardKeySelector BlackboardKey;

    UPROPERTY(EditAnywhere, Category = "BB",
        meta = (
            Categories = "TypeValue",
            EditCondition =
            "Type == EROPBBType::Bool",
            EditConditionHides
            ))
    bool BoolValue = false;

    UPROPERTY(EditAnywhere, Category = "BB",
        meta = (
            Categories = "TypeValue",
            EditCondition =
            "Type == EROPBBType::Int",
            EditConditionHides
            ))
    int32 IntValue = 0;

    UPROPERTY(EditAnywhere, Category = "BB",
        meta = (
            Categories = "TypeValue",
            EditCondition =
            "Type == EROPBBType::Float",
            EditConditionHides
            ))
    float FloatValue = 0.f;
};

/* 
* 타이머 구조체 
*/
USTRUCT(BlueprintType)
struct FROPTimerSetting
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere)
    FName TimerName;

    UPROPERTY(EditAnywhere)
    float MinTime = 0.f;

    UPROPERTY(EditAnywhere)
    float MaxTime = 0.f;
};

/* 
* 태그 존재 시 설정할 타이머 조합
*/
USTRUCT(BlueprintType)
struct FROPStateTimerRule
{
    GENERATED_BODY()
public:
    UPROPERTY(EditAnywhere, meta = (Category = "State"))
    TArray<FROPTimerSetting> Timers;

    UPROPERTY(EditAnywhere, Category = "Timer|State", meta = (Categories = "State"))
    FGameplayTag StateTimerRestartTag;

};
