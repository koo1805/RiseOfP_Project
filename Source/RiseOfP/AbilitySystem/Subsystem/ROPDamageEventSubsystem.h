// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Subsystems/WorldSubsystem.h>
#include <GameplayEffectTypes.h>
#include "ROPDamageEventSubsystem.generated.h"

/**
 * 피해가 확정됐을 때의 정보 (서버)
 */
struct FROPDamageEvent
{
    /* 피해를 받은 캐릭터 (ASC의 Avatar) */
    AActor* Target = nullptr;

    /* 가해자 = 피해 GE를 만든 ASC의 주인 (플레이어는 PlayerState, 몬스터는 몬스터 자신) */
    AActor* Instigator = nullptr;

    /* 피해를 직접 낸 것 (공격한 폰 등) */
    AActor* Causer = nullptr;

    /* 들어온 피해량 (남은 체력으로 자르기 전 값) */
    float Damage = 0.f;

    /* 피해 GE의 컨텍스트 */
    FGameplayEffectContextHandle EffectContext;
};

/* 피해 확정 이벤트 */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnDamageApplied, const FROPDamageEvent& /*DamageEvent*/);

/**
 * 월드 단위 피해 이벤트 (서버)
 *
 * 피해가 확정되는 곳(UROPAttributeSetCommon::PostGameplayEffectExecute)이 알리고,
 * 피해를 받은 쪽이 아닌 곳(가해자 PlayerController 등)이 대상마다 구독하지 않고 한 번만 구독해 받는다.
 * 전역(static) 델리게이트 대신 월드 서브시스템인 이유 : PIE에서 서버·클라이언트 월드가 한 프로세스에 있어도 섞이지 않게.
 *
 * 받는 쪽
 *   - AROPPlayerController(서버) : 자기 PlayerState가 가해자면 그 클라이언트에 피해 숫자를 보낸다
 */
UCLASS()
class RISEOFP_API UROPDamageEventSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    /* 피해 확정 알림 (서버에서만 부른다) */
    void BroadcastDamageApplied(const FROPDamageEvent& DamageEvent);

public:
    FROPOnDamageApplied OnDamageApplied;
};
