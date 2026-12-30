// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameplayEffectTypes.h>
#include <Character/Defines/ROPHitEnums.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include "ROPGameplayEffectContext.generated.h"

/*
 * 프로젝트 전용 이펙트 컨텍스트
 *
 * GAS의 이펙트·큐가 함께 들고 다니는 "누가, 무엇으로" 정보(FGameplayEffectContext)에 우리 값을 더한 것.
 * UROPAbilitySystemGlobals::AllocGameplayEffectContext가 이 타입으로 만들어 주므로, 게임의 모든 이펙트 컨텍스트가 이 타입이다.
 * 큐 매개변수(FGameplayCueParameters)에는 칸을 더할 수 없어서, 큐에 실어 보낼 우리 값은 여기에 둔다.
 *
 * 값을 추가할 때 : 멤버 추가 -> NetSerialize에 읽기·쓰기 추가 (Duplicate는 통째로 복사하므로 그대로)
 */
USTRUCT()
struct RISEOFP_API FROPGameplayEffectContext : public FGameplayEffectContext
{
    GENERATED_BODY()

public:
    /* 핸들에서 전용 컨텍스트 꺼내기. 비었거나 다른 타입이면 nullptr */
    static const FROPGameplayEffectContext* Get(const FGameplayEffectContextHandle& Handle);
    static FROPGameplayEffectContext* Get(FGameplayEffectContextHandle& Handle);

#pragma region [Parent Functions Override]
public:
    virtual UScriptStruct* GetScriptStruct() const override { return FROPGameplayEffectContext::StaticStruct(); }
    virtual FGameplayEffectContext* Duplicate() const override;
    virtual bool NetSerialize(FArchive& Ar, UPackageMap* Map, bool& bOutSuccess) override;
#pragma endregion

public:
    /*
     * 이 타격의 히트 데이터 행 이름 (피격 큐 : 무기 전용 FX·소리 표를 찾는 데 쓴다).
     * 전용 연출이 있는 타격에만 채운다. 없으면 None
     */
    UPROPERTY()
    FName SkillHitRowName = NAME_None;

    /*
     * 피격 FX 각도 (도). 히트 데이터의 HitFxAngle (원작 _hit_fx_angle) -> 피격 큐가 FX를 이 각도로 기울인다.
     * 공격자가 대상을 볼 때 칼날이 지나가는 방향 : 위쪽 0, 양수 = 오른쪽, 음수 = 왼쪽 (추정). 0이면 보내지 않음 = FX 기본 방향
     */
    UPROPERTY()
    float HitFxAngle = 0.0f;

    // 피격 리액션 (Event.Character.Hit) : 모션 / 방향 / 가드 피격 시간(초) -> 모션이 None이면 보내지 않음
    UPROPERTY()
    EROPHitMotionType HitReactMotion = EROPHitMotionType::None;

    UPROPERTY()
    ELOPDirection HitReactDirection = ELOPDirection::Front;

    // 피격 몽타주의 루트 모션 이동 배율 (히트 데이터의 KnockbackScale)
    UPROPERTY()
    float HitReactKnockbackScale = 1.0f;

    // 피격 때 따로 밀어내는 이동 (월드 방향 x 거리 cm)과 시간(초)
    // 몬스터 피격은 서버 안에서만 쓰고, 플레이어의 가드 밀림은 조작 중인 클라이언트에도 보낸다 (NetSerialize)
    UPROPERTY()
    FVector HitReactKnockback = FVector::ZeroVector;

    UPROPERTY()
    float HitReactKnockbackDuration = 0.0f;

    UPROPERTY()
    float HitReactDuration = 0.0f;
};

template<>
struct TStructOpsTypeTraits<FROPGameplayEffectContext> : public TStructOpsTypeTraitsBase2<FROPGameplayEffectContext>
{
    enum
    {
        WithNetSerializer = true,
        WithCopy = true
    };
};
