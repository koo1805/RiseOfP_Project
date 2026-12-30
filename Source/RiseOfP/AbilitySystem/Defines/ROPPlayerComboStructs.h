// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include "ROPPlayerComboStructs.generated.h"

/**
 * 콤보 연결의 확장 데이터 : 이 연결은 "내가 남긴 표식"이 살아 있어야 넘어갈 수 있다 (FROPComboLink::Extension에 넣는다).
 *
 * 표식 = 공격에 맞은 대상에게 서버가 거는 GE (부여 태그 State.Mark.*, 건 사람은 GE의 Instigator).
 * 표식이 있는지는 서버만 정확히 알므로, 이 확장이 붙은 몽타주 끝 연결은 서버가 정해 클라이언트에 알린다
 * (UROPGA_ComboAttackBase의 "서버가 정하는 몽타주 끝 연결").
 *
 * 예 : 장미검 페이블아츠 3타 -> 마무리 (원작 3타 몽타주의 ApplyCommmand RoseSword_HitCheck).
 *      같은 동작에 이 확장이 없는 몽타주 끝 연결을 아래에 두면 표식이 없을 때 그쪽(실패 동작)으로 간다.
 */
USTRUCT(BlueprintType)
struct FROPMarkComboLinkExtension : public FROPComboLinkExtension
{
    GENERATED_BODY()

    /* 살아 있어야 하는 표식 (표식 GE가 부여하는 태그) */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, meta = (Categories = "State.Mark"))
    FGameplayTag RequiredMarkTag;
};

/* 퍼펫 스트링의 줄을 쏜 결과. 서버가 쏘는 순간에 정한다. 아래로 갈수록 할 수 있는 것이 많다 (크기를 비교하므로 순서를 바꾸지 않는다) */
UENUM(BlueprintType)
enum class EROPWireHitResult : uint8
{
    Miss,        /* 빗나감 */
    Repulsed,    /* 맞았지만 튕겨 나온다 (슈퍼아머, 무적) */
    CanFly,      /* 날아갈 수만 있다. 끌어오려 하면 튕겨 나온다 (엘리트, 보스) */
    CanPullOrFly,/* 끌어올 수도 날아갈 수도 있다 (일반 몬스터) */
};

/**
 * 콤보 연결의 확장 데이터 : 이 연결은 퍼펫 스트링의 줄이 대상에 맞았을 때만 넘어간다 (FROPComboLink::Extension에 넣는다).
 *
 * 맞았는지는 서버가 정하므로, 이 확장이 붙은 몽타주 끝 연결은 서버가 정해 클라이언트에 알린다 (UROPGA_PuppetString).
 * 같은 동작에 이 확장이 없는 몽타주 끝 연결을 아래에 두면 빗나갔을 때 그쪽(실패 동작)으로 간다.
 */
USTRUCT(BlueprintType)
struct FROPWireHitComboLinkExtension : public FROPComboLinkExtension
{
    GENERATED_BODY()

    /* 결과가 이것과 같거나 더 좋아야 넘어간다 */
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)
    EROPWireHitResult MinResult = EROPWireHitResult::Repulsed;
};

/* 줄을 쏜 결과 (서버 -> 조작 중인 클라이언트, Event.Ability.LegionArm.WireHit) */
USTRUCT()
struct FROPWireHitPayload
{
    GENERATED_BODY()

    UPROPERTY()
    EROPWireHitResult Result = EROPWireHitResult::Miss;
};

/**
 * 줄에 끌려 날아갈 방향, 거리, 도착 높이 (조작 중인 클라이언트 -> 서버, Event.Ability.LegionArm.WireFly)
 * 두 머신의 포물선이 같아야 위치가 어긋나지 않으므로 클라이언트 값을 쓰고, 서버는 자기가 아는 대상 위치와 비교해 확인한다.
 */
USTRUCT()
struct FROPWireFlyPayload
{
    GENERATED_BODY()

    /* 날아갈 방향 (월드 Yaw, 도) */
    UPROPERTY()
    float Yaw = 0.f;

    /* 수평 거리 (cm) */
    UPROPERTY()
    float Distance = 0.f;

    /* 도착 높이 - 출발 높이 (cm) */
    UPROPERTY()
    float EndHeight = 0.f;

    /* 출발점과 도착점을 잇는 선 위로 가장 높이 뜨는 높이 (cm) */
    UPROPERTY()
    float ArcHeight = 0.f;

    /* 날아가는 시간 (초) */
    UPROPERTY()
    float Duration = 0.f;
};
