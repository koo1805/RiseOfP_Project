// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Player/ROPGA_PlayerComboAttack.h>
#include "ROPGA_PlayerLegionArm.generated.h"

struct FROPActionProperty_LegionGaugeCost;

/**
 * 플레이어 리전암 Ability : 콤보처럼 몽타주를 이어 가는 팔 (원작 기본 팔 SK_PC_Arm_Normal_*)
 *
 * 플레이어 콤보 공격과 같은 방식으로 돌고, 읽는 데이터만 다르다.
 *  - 동작 데이터 : 액션 그룹이 아니라 장착한 리전암 아이템의 ActionSet (LegionArm 속성). 무기를 바꿔도 달라지지 않는다
 *  - 콤보 표     : ComboTables[Combo.LegionArm]
 *  - 입력        : Input.Ability.LegionArm. 누르면 차지 동작으로 시작하고, 차지 구간(InputWindow.Apply.Attack.Charge)에서 떼면 짧은 공격으로 넘어간다
 *  - 연속        : 실행 중 같은 입력 + 적용 구간 InputWindow.Apply.LegionArm → 다음 동작
 *
 * 게이지 (동작 속성 Legion Gauge Cost) : 시작하거나 넘어갈 때 RequireGauge만큼 있어야 하고, 타격 판정이 열릴 때 서버가 ConsumeGauge만큼 뺀다 (헛쳐도 줄어든다).
 * 타격   : 공격력, 강인도 공격력, 페이블 충전량은 들고 있는 무기가 아니라 리전암 아이템의 값을 쓴다 (동작 속성 Weapon Hit에 적은 타격만 무기 값).
 * 어빌리티는 리전암 아이템의 GrantAbility가 부여한다 (장착 중에만 있다).
 */
UCLASS()
class RISEOFP_API UROPGA_PlayerLegionArm : public UROPGA_PlayerComboAttack
{
    GENERATED_BODY()

public:
    UROPGA_PlayerLegionArm();

protected:
    /* 발동 조건 : 누른 입력으로 고를 시작 동작이 있고 그 동작에 필요한 게이지가 있어야 한다 (하던 공격을 끊기 전에 검사한다) */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;

    /* 다음 동작에 필요한 게이지도 검사한다 */
    virtual bool CanAdvanceToLink(const FROPComboLink& Link) const override;

    /* 장착한 리전암 아이템의 동작 데이터 */
    virtual const UROPActionSetData* FindActionSet(const FGameplayAbilityActorInfo* ActorInfo) const override;
    virtual UAnimMontage* FindActionMontage(const FName& ActionName) const override;

    /* 서버 : 타격 판정이 열릴 때 게이지를 뺀다 */
    virtual void OnHitWindowOpened(int32 HitIndex, const FROPSkillHitRow* SkillHitRow) override;

    /* 리전암 아이템의 공격력 / 페이블 충전량 */
    virtual float GetHitAttackPower() const override;
    virtual float GetFableGainOnAttack() const override;

    /* 타격 정보에 리전암으로 때렸다고 적는다 (HitSource) */
    virtual void ApplyHitDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) override;

    /* 근접 타격 한 번으로 사라지는 공격력 버프는 리전암 피해에 들어가지 않으므로 지우지도 않는다 */
    virtual void ConsumeMeleeHitBuffs() override;

    /* 타격 판정이 열릴 때 게이지를 뺄지. 자기가 정한 순간에 빼는 팔은 false */
    virtual bool ConsumesGaugeOnHitWindow() const { return true; }

    /* 서버 : 지금 동작의 ConsumeGauge만큼 게이지를 뺀다. 타격 판정이 없는 팔은 자기가 정한 순간에 부른다 (퍼펫 스트링 = 줄을 쏠 때) */
    void ConsumeLegionGauge();

private:
    /* 그 동작의 게이지 비용. 비용 속성이 없으면 nullptr */
    const FROPActionProperty_LegionGaugeCost* FindGaugeCost(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const;

    /* 그 동작에 필요한 게이지가 있는지. 비용 속성이 없는 동작은 항상 true */
    bool HasLegionGaugeFor(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const;

private:
    /* 서버 : 지금 열린 판정이 들고 있는 무기의 타격인지 (동작 속성 Weapon Hit) */
    bool bWeaponHit = false;
};
