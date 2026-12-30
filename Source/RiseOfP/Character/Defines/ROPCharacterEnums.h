// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPCharacterEnums.generated.h"

/* 이동, 회전 계산에 사용하는 입력 의도 플래그. 여러 플래그를 OR로 조합할 수 있다.
   (8개를 넘어 uint16 — 리플렉션이 필요 없어 UENUM이 아니다. 이동 패킷에는 값이 None이 아닐 때만 2바이트가 실린다) */
enum class EROPMovementInputFlags : uint16
{
    None = 0,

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

    /* 반응 중 (낙하·착지 등). 조작 중인 머신의 태그(State.Reaction 및 하위 태그)로 켜진다. Action과 같은 이유로 입력 플래그에 둔다. */
    Reaction = 1 << 8,

    /* 가드 키로 실행 중인 동작을 끝냄 (가드 구간 InputWindow.Apply.Guard 안에서 가드 키가 눌려 있는 이동에만 켜진다).
       MoveCancel과 같은 방식으로 서버도 같은 이동에서 동작을 끝낸다. 이동 입력이 없어도 되므로 따로 둔다. */
    GuardCancel = 1 << 9,

    /* 줄에 끌려 날아가는 중 (UROPAbilityTask_WireFly). 서버는 이 플래그가 처음 실린 이동에서 같이 날기 시작한다.
       워낙 빨라서(35 m/s) 이동 하나만 어긋나도 약 38 cm가 벌어진다. */
    WireFly = 1 << 10,

    /* 점프 스매시로 떠 있는 중 (UROPGA_PuppetString). 켜져 있는 이동은 비행 모드로 계산한다 (몽타주 루트 모션의 높이 이동이 적용된다).
       서버는 이 플래그가 처음 실린 이동에서 같은 동작을 시작하고, 빠진 이동부터 떨어진다. */
    WireSmash = 1 << 11,

    /* 틈에 끼인 자리에서 빠져나온다 (UROPCharacterMovementComponent::UpdateUnstuck). 빠져나오는 이동 하나에만 켜진다.
       서버와 클라이언트가 따로 판단하면 몇 이동 어긋나 나왔다가 다시 끌려 들어간다 → 클라이언트가 정하고 서버는 검사한 뒤 같은 이동에서 한다. */
    Unstuck = 1 << 12,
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

    /* 반응 중 (낙하·착지 등). 속도 제한은 없고, 이 상태인 동안 가드·질주 상태가 꺼진다 */
    Reaction = 1 << 7,
};
ENUM_CLASS_FLAGS(EROPMovementStateFlags);

/**
 * 머리 위 체력바(UROPHeadTagComponent) 상태 플래그. 각 머신이 스스로 정한다(복제 안 함).
 * 보일 이유가 하나라도 있고 숨길 이유가 하나도 없으면 보인다.
 * (8개를 넘어 uint16 — 리플렉션이 필요 없어 UENUM이 아니다)
 */
enum class EROPHeadTagFlags : uint16
{
    None = 0,

    /* [보일 이유] 체력이 줄어든 뒤 표시 시간 안 */
    Damaged = 1 << 0,

    /* [보일 이유] 이 머신의 로컬 플레이어가 잠근 대상 */
    LockedOn = 1 << 1,

    /* [보일 이유] 시험용 콘솔 ROP.Debug.HeadTagAlwaysShow */
    DebugAlwaysShow = 1 << 2,

    /* [숨길 이유] 주인 사망 (State.Dead) */
    OwnerDead = 1 << 3,

    /* [숨길 이유] 로컬 HUD가 숨겨짐 (기절·사망, 화면을 덮는 UI) */
    HUDHidden = 1 << 4,

    /* [숨길 이유] 아직 주인 ASC를 못 찾음 */
    Unbound = 1 << 5,

    /* [상태] 지금 위젯을 보이게 했음 */
    Shown = 1 << 6,

    /* [보일 이유] 항상 표시 (플레이어 이름표, 원작 조력자 E_ALWAYS) */
    AlwaysShow = 1 << 7,

    /* [숨길 이유] 이 머신이 조종하는 캐릭터 (내 머리 위에는 안 띄움) */
    LocallyControlled = 1 << 8,

    /* [숨길 이유] 로컬 카메라에서 MaxShowDistance보다 멂 */
    TooFar = 1 << 9,
};
ENUM_CLASS_FLAGS(EROPHeadTagFlags);

/* 몬스터 종족 (원작 NPCInfo의 _npc_kind : ELNPCType). 지금은 보스 처치 알림의 아이콘을 고르는 데 쓴다 */
UENUM(BlueprintType)
enum class EROPMonsterKind : uint8
{
    None        UMETA(DisplayName = "None"),        // 정하지 않음
    Carcass     UMETA(DisplayName = "Carcass"),     // 카커스
    Puppet      UMETA(DisplayName = "Puppet"),      // 인형
    Stalker     UMETA(DisplayName = "Stalker"),     // 스토커
    Reborner    UMETA(DisplayName = "Reborner"),    // 리보너
    Etc         UMETA(DisplayName = "Etc"),         // 그 밖
};
