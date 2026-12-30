// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Engine/DataTable.h>
#include "ROPMonologueRow.generated.h"

class AROPMonsterBase;
class USoundBase;

/* 보스가 대사를 하게 되는 일 (원작 DialogMonsterMonologueInfo의 _event_type) */
UENUM(BlueprintType)
enum class EROPBossMonologueEvent : uint8
{
    Engage          UMETA(DisplayName = "Engage"),          // 전투 시작 (원작 E_GET_AGGRO)
    UseSkill        UMETA(DisplayName = "Use Skill"),       // 보스가 스킬을 쓰기 시작 (원작 E_USE_SKILL)
    PlayerDowned    UMETA(DisplayName = "Player Downed"),   // 보스전 중 플레이어가 쓰러짐 (원작 E_DEAD_IN_BOSSROOM)
    BossDead        UMETA(DisplayName = "Boss Dead"),       // 보스 사망 (원작 E_ON_DIE)
};

/* 대사 한 줄 */
USTRUCT(BlueprintType)
struct FROPBossMonologueLine
{
    GENERATED_BODY()

    /* 자막 (리치 텍스트. 원작 문구의 <Monolog>…</> 태그 그대로) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (MultiLine = "true"))
    FText Text;

    /* 음성 (원작 DialogSoundTable의 큐). 클라이언트가 재생할 때 불러온다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
    TSoftObjectPtr<USoundBase> Voice;

    /* 대사 길이(초) = 음성 길이. 자막을 이만큼 띄우고, 서버는 이 동안 다른 대사를 고르지 않는다 (서버는 음성을 불러오지 않는다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (ClampMin = "0.0", Units = "Seconds"))
    float Duration = 3.f;
};

/**
 * 보스 대사 표의 행 (원작 DialogMonsterMonologueInfo 한 행 + DialogQuestInfo의 그 대사 묶음 + DialogSoundTable을 합친 것)
 *
 * 행 이름 = 대사 묶음 이름 (원작 _dialog_code_name). 서버가 고른 (행 이름, 줄 번호)만 클라이언트로 간다.
 * 서버(UROPBossEncounterComponent)는 지금 보스의 클래스와 일어난 일로 행을 찾고, 간격·횟수를 본 뒤 Lines 중 하나를 고른다.
 */
USTRUCT(BlueprintType)
struct FROPBossMonologueRow : public FTableRowBase
{
    GENERATED_BODY()

    /* 이 대사를 하는 보스 (부모 클래스로 적어도 된다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
    TArray<TSoftClassPtr<AROPMonsterBase>> BossClasses;

    /* 어떤 일이 생겼을 때 하는 대사인가 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
    EROPBossMonologueEvent Event = EROPBossMonologueEvent::Engage;

    /* Event가 UseSkill일 때 : 이 스킬 중 하나를 쓰기 시작하면 (스킬 데이터의 OriginalCodeName = 원작 스킬 코드. 비어 있는 스킬은 ActionName).
       비우면 모든 스킬 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
    TArray<FName> SkillNames;

    /* Event가 UseSkill일 때 : 그 스킬을 이 보스가 몇 번째 쓸 때부터 하는 대사인가 (1 = 처음부터).
       SkillUseInterval과 함께 한 스킬의 대사를 사용 횟수에 따라 바꾼다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (ClampMin = "1"))
    int32 FirstSkillUse = 1;

    /* Event가 UseSkill일 때 : FirstSkillUse번째 뒤로 몇 번 쓸 때마다 다시 하는가 (1 = 매번, 2 = 한 번 걸러, 0 = FirstSkillUse번째 한 번만) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (ClampMin = "0"))
    int32 SkillUseInterval = 1;

    /* 일이 생긴 뒤 이만큼 지나서 말한다 (초) (원작 _delay_time ÷ 1000).
       0보다 크면 다른 행과 상관없이 예약되고, 말할 때 플레이어가 모두 쓰러져 있으면 하지 않는다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (ClampMin = "0.0", Units = "Seconds"))
    float Delay = 0.f;

    /* 다른 대사가 나오는 중이면 끊고 말한다 (꺼져 있으면 이번에는 하지 않는다) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
    bool bInterruptCurrent = false;

    /* 이 대사를 한 뒤 다시 하기까지의 최소 간격(초) (원작 _monologue_cooltime ÷ 1000) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (ClampMin = "0.0", Units = "Seconds"))
    float Cooldown = 0.f;

    /* 한 판에서 이 대사를 하는 최대 횟수. 0 = 제한 없음 (원작 _count) */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue", meta = (ClampMin = "0"))
    int32 MaxCount = 0;

    /* 대사 줄. 여러 줄이면 그중 하나를 무작위로 고른다 */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Monologue")
    TArray<FROPBossMonologueLine> Lines;
};
