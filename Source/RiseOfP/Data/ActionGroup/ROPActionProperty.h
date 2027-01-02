// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <StructUtils/InstancedStruct.h>
#include "ROPActionProperty.generated.h"

/**
 * 동작 속성 기반 구조체 (액션 그룹 동작 정의 FROPActionDefinition::Properties에 넣는다)
 * 동작마다 필요한 것만 자식 구조체로 추가한다. 같은 타입은 한 동작에 하나만 넣는다 (데이터 검증이 잡는다).
 * 아이템 속성(FROPItemProperty)과 같은 방식이다.
 */
USTRUCT(BlueprintType)
struct FROPActionProperty
{
    GENERATED_BODY()
};

/**
 * 페이블아츠 칸 비용 (원작 SkillInfo._require_frenzy_unit_count / _consume_frenzy_unit_count)
 *  - RequireUnits : 시작(또는 다음 타로 넘어갈) 때 이만큼 찬 칸이 있어야 한다
 *  - ConsumeUnits : 몽타주의 "Consume Fable (ROP)" 노티파이 시점에 서버가 이만큼 뺀다 (원작도 시작이 아니라 노티파이 시점에 뺀다)
 * 이 속성이 없는 동작 = 비용 없음 (페이블아츠가 아닌 동작, 페이블아츠의 후속 동작)
 */
USTRUCT(BlueprintType, DisplayName = "Fable Cost")
struct FROPActionProperty_FableCost : public FROPActionProperty
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fable", meta = (ClampMin = "0", ClampMax = "6"))
    int32 RequireUnits = 1;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fable", meta = (ClampMin = "0", ClampMax = "6"))
    int32 ConsumeUnits = 1;
};

/* 페이블아츠 종류 (원작 ELActionCategory E_FABLE_ARTS / _DEF / _UTIL). HUD 무기 칸의 아이콘을 고른다 */
UENUM(BlueprintType)
enum class EROPFableArtType : uint8
{
    Attack,
    Defense,
    Utility
};

/* 페이블아츠 키를 누르는 방식 (원작 ELInputTypeHudOnly). HUD 무기 칸의 키 안내를 고른다 */
UENUM(BlueprintType)
enum class EROPFableInputStyle : uint8
{
    /* 한 번 누름 */
    Press,
    /* 다시 눌러 이어 감 (F > F > F) */
    Combo,
    /* 누르고 있기 */
    Hold
};

/**
 * HUD 무기 칸에 보일 페이블아츠 정보 (표시 전용)
 * 페이블아츠 콤보 표(Combo.FableArt)의 시작 동작에 넣는다. 이 속성이 없는 시작 동작은 HUD에 보이지 않는다.
 * 아이템이 아니라 동작에 두는 이유 : 같은 무기라도 상태에 따라 시작 동작이 바뀐다 (변형 대검 : 접힘 = 누르고 있기, 펼침 = 3연속)
 * 필요한 칸 수는 여기에 적지 않는다 (Fable Cost에서 읽는다)
 */
USTRUCT(BlueprintType, DisplayName = "Fable Display")
struct FROPActionProperty_FableDisplay : public FROPActionProperty
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fable")
    EROPFableArtType Type = EROPFableArtType::Attack;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fable")
    EROPFableInputStyle InputStyle = EROPFableInputStyle::Press;
};

/**
 * 리전암 게이지 비용 (원작 SkillInfo._require_slave_magazine_point, SkillHitInfo._consume_slave_magazine)
 *  - RequireGauge : 시작하거나 다음 동작으로 넘어갈 때 게이지가 이만큼 있어야 한다
 *  - ConsumeGauge : 타격 판정이 열릴 때(주먹이 나가는 순간) 서버가 이만큼 뺀다. 맞았는지와 상관없다
 * 이 속성이 없는 동작 = 게이지 없이 쓸 수 있다
 */
USTRUCT(BlueprintType, DisplayName = "Legion Gauge Cost")
struct FROPActionProperty_LegionGaugeCost : public FROPActionProperty
{
    GENERATED_BODY()

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float RequireGauge = 0.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float ConsumeGauge = 0.f;
};

/**
 * 줄에 끌려 대상에게 날아가는 동작 (퍼펫 스트링, 원작 BP_Action_SlaveArm_GrappleGun_Following)
 * 이 속성이 있는 동작으로 넘어가면 갈고리가 닿은 뒤 대상 앞까지 포물선으로 날아간다. 대상을 끌어오지는 않는다.
 */
USTRUCT(BlueprintType, DisplayName = "Wire Fly")
struct FROPActionProperty_WireFly : public FROPActionProperty
{
    GENERATED_BODY()

    /* 날아가는 처음 속도(cm/s)와 중력(cm/s^2). 거리에 맞는 각도와 높이는 이 둘로 정해진다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "1.0"))
    float Speed = 3500.f;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "1.0"))
    float Gravity = 7000.f;

    /* 도착했을 때 대상과 몸(캡슐) 사이에 남기는 거리(cm) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float StopGap = 10.f;

    /* 동작을 시작한 뒤 출발할 때까지의 시간(초, 원작 TimeDelay_Before_Target_Pulling). 갈고리가 아직 닿지 않았으면 닿을 때 출발한다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float StartDelay = 0.2f;
};

/**
 * 날아가 도착한 뒤 뛰어올라 내려찍는 동작 (퍼펫 스트링, 원작 BP_Action_SlaveArm_GrappleGun_JumpSmash)
 * 이 속성이 있는 동작은 비행 모드로 시작해 몽타주 루트 모션의 높이 이동을 그대로 따라 뜬다.
 */
USTRUCT(BlueprintType, DisplayName = "Wire Smash")
struct FROPActionProperty_WireSmash : public FROPActionProperty
{
    GENERATED_BODY()

    /* 몽타주의 이 위치(초)부터 떨어진다 (원작 LAnimNotify_SetMovementMode Falling) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm", meta = (ClampMin = "0.0"))
    float FallTime = 1.4f;
};

/**
 * 리전암 동작 중 리전암이 아니라 들고 있는 무기로 때리는 타격 (원작 SkillHitInfo._skill_hit_type이 E_WEAPON)
 * 공격력, 강인도 공격력, 페이블 충전량을 무기에서 읽는다.
 */
USTRUCT(BlueprintType, DisplayName = "Weapon Hit")
struct FROPActionProperty_WeaponHit : public FROPActionProperty
{
    GENERATED_BODY()

    /* 타격 번호 (판정 노티파이의 Hit Index) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "LegionArm")
    TArray<int32> HitIndices;
};
