// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_FallDamage.generated.h"

class UDataTable;

/**
 * 낙하 피해 Ability (서버 전용)
 *
 * 서버의 이동 컴포넌트가 보내는 이벤트로 발동해 피해 GE를 자기 자신에게 적용하고 바로 끝난다.
 *  - Event.Character.Movement.Landed  : 착지. EventMagnitude = 서버가 잰 떨어진 높이(cm) -> 테이블(FallDamageTable)에서 피해 비율을 찾는다.
 *  - Event.Character.Movement.FellOut : 낙사 (맵 밖으로 떨어져 마지막 안전 지점으로 되돌려짐) -> FellOutDamageRatio.
 *
 * 착지 Ability(UROPGA_Land)와 분리되어 있다. 착지 Ability는 클라이언트가 요청해 발동하고 높이도 클라이언트가 잰 값이라
 * 피해 계산에 쓰지 않는다. 여기서는 서버가 확인한 이동만 기준으로 하므로, 클라이언트가 착지 Ability를 요청하지 않아도 피해는 같다.
 * (질주 스태미나 소모 UROPGA_SprintDrain과 같은 구조)
 *
 * 피해 GE의 Spec에는 피해 종류 태그를 동적으로 붙인다 (Damage.Type.Fall, 강착지 높이 이상이면 Damage.Type.Fall.Heavy,
 * 낙사면 Damage.Type.Fall.OutOfWorld). 체력이 0이 되면 이 태그가 체력 0 이벤트의 InstigatorTags로 넘어가
 * 기절 Ability(UROPGA_HealthDepleted)가 낙하 전용 쓰러짐 몽타주를 고른다.
 *
 * 피해 비율은 데이터 테이블(행 FROPFallDamageRow)에 있다. 원작 FallingHeightDamageInfo를 옮긴 테이블 :
 * /Game/Data/Table/FallingHeightDamageTable (7 m 20%, 1 m마다 +5%, 15 m 60%, 16 m 80%, 17 m 100%, 이후 계속 증가).
 * 원작의 무게 보정(FallingWeightDamageInfo)은 무게 체계가 없어 넣지 않았다.
 */
UCLASS()
class RISEOFP_API UROPGA_FallDamage : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_FallDamage();

public:
    /* 낙하 대상이 아닌 캐릭터(액션 그룹에 RequiredActionName 몽타주가 없음)는 낙하 피해도 받지 않는다 */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
    /* 떨어진 높이(cm)에 해당하는 피해 비율 (테이블에서 Height가 FallHeight 이하인 행 중 가장 높은 행). 테이블이 없으면 0 */
    float FindDamageRatio(float FallHeight) const;

    /* 피해 GE를 자기 자신에게 적용한다 (피해량 = 최대 체력 x DamageRatio) */
    void ApplyFallDamage(float DamageRatio, const FGameplayTagContainer& DamageTypeTags);

    /* 이동 컴포넌트의 낙하 추적 로그와 같은 스위치 (ROP.Debug.Falling) */
    static bool IsFallingDebugEnabled();

private:
    /* 피해 GE (Instant, IncomingDamage += SetByCaller Data.Damage) */
    UPROPERTY(EditDefaultsOnly, Category = "Fall Damage")
    TSubclassOf<UGameplayEffect> FallDamageEffectClass;

    /* 높이별 피해 비율 테이블 (행 FROPFallDamageRow) */
    UPROPERTY(EditDefaultsOnly, Category = "Fall Damage", meta = (RequiredAssetDataTags = "RowStructure=/Script/RiseOfP.ROPFallDamageRow"))
    TObjectPtr<UDataTable> FallDamageTable;

    /* 이 높이(cm) 이상이면 Damage.Type.Fall.Heavy를 붙인다 (착지 Ability의 HeavyLandingHeight와 같은 값으로 둘 것) */
    UPROPERTY(EditDefaultsOnly, Category = "Fall Damage", meta = (ClampMin = "0.0"))
    float HeavyFallHeight = 700.f;

    /**
     * 액션 그룹에 이 동작의 몽타주가 있는 캐릭터만 낙하 피해를 받는다 (None이면 조건 없음).
     * 낙하 Ability(UROPGA_Falling)의 FallingActionName과 같은 값으로 둔다 : 낙하 동작을 하는 캐릭터 = 낙하 피해를 받는 캐릭터.
     * 원작에 낙하 몽타주가 없는 몬스터(곰, 리더 등)는 낙하 동작도 피해도 없다 (2026-12-20 사용자 결정)
     */
    UPROPERTY(EditDefaultsOnly, Category = "Fall Damage")
    FName RequiredActionName = TEXT("Falling");

    /* 낙사 피해 비율 (1 이상 = 바로 기절) */
    UPROPERTY(EditDefaultsOnly, Category = "Fall Damage", meta = (ClampMin = "0.0"))
    float FellOutDamageRatio = 10.f;
};
