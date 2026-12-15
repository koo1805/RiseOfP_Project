// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPCharacterEnums.generated.h"

/* 이동, 회전 계산에 사용하는 입력 의도 플래그. 여러 플래그를 OR로 조합할 수 있다. */
UENUM(meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EROPMovementInputFlags : uint8
{
    None = 0            UMETA(Hidden),

    /* 질주 상태, 질주 입력이 눌렸을때 설정 */
    Sprint = 1 << 0,

    Guard = 1 << 1,

    Focus = 1 << 2,

    /* 행동 중 걷기 제한. 입력이 아니라 조작 중인 머신의 태그(State.Action 및 하위 태그)로 켜지지만,
       이동 패킷에 실어 서버와 같은 시점에 적용하기 위해 입력 플래그에 둔다. */
    Action = 1 << 3,

    /* 전신 어빌리티(공격 등) 실행 중. Action과 같은 이유로 입력 플래그에 둔다.
       조작 중인 머신의 태그(State.UseAbility 및 하위 태그)로 켜진다. */
    UseAbility = 1 << 4,

    /* 행동 불능 (기절·사망). 조작 중인 머신의 태그(State.Downed, State.Dead)로 켜진다. Action과 같은 이유로 입력 플래그에 둔다. */
    Incapacitated = 1 << 5,

    /* 이동 정지 (상호작용 등). 조작 중인 머신의 태그(State.Movement.Immobile)로 켜진다. Action과 같은 이유로 입력 플래그에 둔다. */
    Immobile = 1 << 6,

    /* 이동 입력으로 실행 중인 동작을 끝냄 (이동 허용 구간 InputWindow.Allow.Move 안에서 이동 입력이 들어온 이동에만 켜진다).
       서버는 이 플래그가 실린 이동을 처리하기 직전에 같은 동작을 끝낸다 = 클라이언트와 같은 이동에서 걷기로 넘어간다. */
    MoveCancel = 1 << 7,
};
ENUM_CLASS_FLAGS(EROPMovementInputFlags);

/**
 * 실제 이동 상태 플래그. 이동 컴포넌트가 매 이동 직전에 입력 의도(EROPMovementInputFlags)와
 * 조건을 보고 결정한다. 이동 속도, 애니메이션, 다른 클라이언트로의 복제는 이 값을 쓴다.
 */
UENUM(meta = (Bitflags, UseEnumValuesAsMaskValuesInEditor = "true"))
enum class EROPMovementStateFlags : uint8
{
    None = 0            UMETA(Hidden),

    /* 질주 상태 (최대 속도 = SprintMaxWalkSpeed) */
    Sprint = 1 << 0,

    /* 방어 동작 중 걷기 제한 (최대 속도 = ActionMaxWalkSpeed) */
    Guard = 1 << 1,

    /* 타겟 포커싱 걷기 제한 (최대 속도 = ActionMaxWalkSpeed) */
    Focus = 1 << 2,

    /* 행동 중 걷기 제한 (최대 속도 = ActionMaxWalkSpeed) */
    Action = 1 << 3,

    /* 전신 어빌리티(공격 등) 실행 중. 속도 제한은 없고, 이 상태인 동안 가드·질주 상태가 꺼진다 */
    UseAbility = 1 << 4,

    /* 행동 불능 (기절·사망). 최대 속도 0, 회전 안 함, 질주·가드·포커스 상태가 꺼진다 (몽타주 루트 모션은 그대로 적용) */
    Incapacitated = 1 << 5,

    /* 이동 정지 (상호작용 등). 최대 속도 0, 회전 안 함 (몽타주 루트 모션은 그대로 적용).
       질주·가드는 함께 붙는 State.Action으로 꺼진다 */
    Immobile = 1 << 6,
};
ENUM_CLASS_FLAGS(EROPMovementStateFlags);