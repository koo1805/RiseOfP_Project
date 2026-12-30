// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPAIEnums.generated.h"

/**
 * 몬스터가 처음 생성됐을 때 하는 행동 (시작 행동).
 * 몬스터 배치 인스턴스에서 고르고(AROPMonsterBase::InitialBehavior), AI 컨트롤러가 BT를 시작할 때 블랙보드 키(InitialBehavior)에 넣는다.
 * BT는 값마다 가지를 두고(Blackboard 데코레이터), 그 행동이 끝나면 키를 None으로 바꿔 공통 전투 가지로 넘어간다.
 * 새 시작 행동은 값 하나와 BT 가지 하나를 추가하면 된다.
 */
UENUM(BlueprintType)
enum class EROPMonsterInitialBehavior : uint8
{
    None        UMETA(DisplayName = "None"),        // 시작 행동 없음 (바로 전투 대기, 시작 행동이 끝난 뒤에도 이 값)
    Opening     UMETA(DisplayName = "Opening"),     // 등장 대기 자세 → 대상 발견 시 일어남 (Play Opening)
    Patrol      UMETA(DisplayName = "Patrol"),      // 순찰 (아직 없음)
};

/*
* 공격 선택 분류
*/
UENUM(BlueprintType)
enum class EROPSkillSelectionMode : uint8
{
    SpecifiedSkill      UMETA(DisplayName = "지정 스킬"),
    WeightedCandidates  UMETA(DisplayName = "가중치 스킬"),
    ChosenSkill         UMETA(DisplayName = "선선택 스킬")
};

/* 
* 블랙보드 타입 
*/
UENUM(BlueprintType)
enum class EROPBBType : uint8
{
    Int,
    Float,
    Bool,
};

/*
* 타이머 옵션
*/
UENUM(BlueprintType)
enum class EROPTimerFunctionType : uint8
{
    Start UMETA(DisplayName = "Start"),
    Clear UMETA(DisplayName = "Clear"),
    StartIfAbsent UMETA(DisplayName = "Start If Absent")
};
