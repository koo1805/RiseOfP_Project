// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include "ROPGA_PlayerComboAttack.generated.h"

/**
 * 플레이어 콤보 공격 Ability
 *
 * 공격 입력(Input.Ability.Attack.*)으로 발동하고, 실행 중 들어온 공격 입력을 몽타주의 입력 구간에 따라 처리한다.
 * (입력 구간은 몽타주의 "Input Window (ROP)" 노티파이가 알리고, 넘김 태스크가 열린 구간을 기억한다. ASC 태그는 쓰지 않는다)
 *
 * 키를 눌렀을 때 (그 입력의 연결 중 차지 구간이 아닌 것이 대상)
 *  - 현재 동작에 그 입력의 연결이 없음                      → 무시
 *  - 연결의 적용 구간(ApplyWindowTag)이 열려 있음            → 바로 다음 동작으로 넘김
 *  - 적용 구간은 아직인데 예약 구간(InputWindow.Reserve)임   → 입력을 기억해 두고 적용 구간이 열리는 순간 넘김
 *  - 둘 다 아님                                              → 무시
 *
 * 차지 구간 (InputWindow.Apply.Attack.Charge)
 *  - 강공격은 항상 차지 공격(CA)으로 시작한다.
 *  - 차지 구간이 열려 있는 동안 그 연결의 입력 키가 떼어져 있으면 그 연결로 넘긴다 (→ 일반 강공격 SA).
 *    구간이 열리는 순간 이미 떼어져 있는 경우(짧게 누름)와, 구간 안에서 떼는 경우 모두 해당한다.
 *  - 구간이 끝날 때까지 누르고 있으면 연결을 타지 않고 차지 공격이 이어진다.
 *
 * 입력 판단은 조작 중인 클라이언트에서만 한다. 서버는 넘김 태스크가 클라이언트의 요청을 검증한다.
 * Ability를 부여할 때 입력 태그(Input.Ability.Attack.Light / Heavy)를 DynamicTag로 지정한다.
 */
UCLASS()
class RISEOFP_API UROPGA_PlayerComboAttack : public UROPGA_ComboAttackBase
{
    GENERATED_BODY()

public:
    UROPGA_PlayerComboAttack();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
    virtual void OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger) override;

    /* 기억해 둔 다음 타 입력을 버린다 (공격 중에 다른 입력이 예약됐을 때 ASC가 부른다) */
    virtual void ClearReservedInput() override;

    /* 가드 구간에서 가드 키로 끊을 수 있다. 다음 타를 미리 눌러 두었으면 그 공격이 먼저다
       (원작 구간은 대개 공격이 가드보다 먼저 열리지만, 장검 NA3처럼 가드가 먼저 열리는 몽타주가 있다) */
    virtual bool CanEndByGuardInput() const override { return !ReservedInputTag.IsValid(); }

    /* 공격 키를 누른 순간의 질주 여부를 조작 중인 클라이언트가 판정해 발동 요청에 싣는다 (FROPGameplayAbilityTargetData_ComboStart) */
    virtual void FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo, FGameplayEventData& EventData) const override;

protected:
    virtual FGameplayTag GetStartInputTag(const FGameplayEventData* TriggerEventData) const override;

    /* 질주 공격 조건이 받아들여지면(AcceptSprintStart) 캐릭터 태그 사본에 State.Sprint.Recent를 더해 시작 동작을 고른다 */
    virtual FName ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const override;

    virtual void OnComboAdvanced(const FName& NewAction) override;

    /* 낙하 공격 착지 : 내려찍기의 회전 구간이 쓸 방향을 착지 순간 기준으로 다시 정한다 */
    virtual void OnFallAttackLanded() override;

    /* 입력 구간이 열림. 차지 구간이면 차지 취소를 검사하고, 기억해 둔 입력의 적용 구간이면 넘긴다 */
    virtual void OnInputWindowOpened(const FGameplayTag& WindowTag) override;

    /* 데미지가 들어간 타격 (서버) : 페이블 충전, 가드 리게인 회복, 무기 내구도 소모 */
    virtual void OnHitDamageApplied(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) override;

    /* 차지 구간에서 차지를 계속할지 (false면 차지 연결로 넘어간다). 기본 : 그 연결의 입력 키가 눌려 있으면 계속 */
    virtual bool ShouldKeepCharging(const FROPComboLink& ChargeLink) const;

private:
    /*
     * 페이블 충전 (FableGainEffectClass를 지정한 경우만)
     *  - 양   : GetFableGainOnAttack (든 무기의 FableGainOnAttack, 리전암은 리전암의 값) x 히트 데이터 FableGainRatio (원작 _attack_gain_frenzy_point_ratio / 1000, 0이면 충전 안 함)
     *  - 적용 : 공격자 자신에게 FableGainEffectClass (SetByCaller Data.Fable.Gain)
     */
    void ApplyFableGainOnHit(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    /* 쌓인 가드 리게인으로 체력 회복 : 최대 가드 리게인 x 든 무기의 GuardRegainAttackHeal x 히트 데이터 GuardRegainHealRatio (0이면 회복 안 함) */
    void RecoverGuardRegainOnHit(const FROPSkillHitRow* SkillHitRow);

    /* 든 무기의 내구도 소모 : 무기의 DurabilityCostOnAttack x 히트 데이터 DurabilityCostRatio (리전암, 표식 폭발은 0) */
    void ConsumeWeaponDurabilityOnHit(const FROPSkillHitRow* SkillHitRow);

protected:
    /* 근접 타격 한 번으로 사라지는 버프 (State.Buff.ConsumeOnMeleeHit) 를 지운다. 타격 직후 서버에서 */
    virtual void ConsumeMeleeHitBuffs();

    /* 아바타가 지금 든 무기(Weapons 슬롯)의 공격 충전 기준값. 무기가 없거나 아이템 데이터가 아직 로드되지 않았으면 0 */
    virtual float GetFableGainOnAttack() const;

private:
    /* 발동 요청에 실린 질주 여부 (FROPGameplayAbilityTargetData_ComboStart). 없으면 false */
    static bool ReadSprintingFromEventData(const FGameplayEventData* TriggerEventData);

    /**
     * 발동 요청의 질주 여부를 받아들일지.
     *  - 직접 판정한 머신(조작 중인 클라이언트, 리슨 서버 호스트) : 받은 값 그대로
     *  - 서버(원격 플레이어의 요청) : 서버 기록상 ServerSprintAttackTolerance초 안에 질주 이동이 있었을 때만
     */
    bool AcceptSprintStart(bool bClientSprinting) const;

    /* 키를 눌렀을 때의 처리 (바로 넘김 / 예약 / 무시) */
    void HandleInputPressed(const FGameplayTag& InputTag);

    /* 누른 입력으로 넘길 연결 : 현재 동작에서 입력이 같고 적용 구간이 키 상태를 보는 구간(차지, 리전암 누르고 있기)이 아닌 연결. 없으면 nullptr */
    const FROPComboLink* FindPressLink(const FGameplayTag& InputTag) const;

    /* 차지 연결 : 현재 동작에서 적용 구간이 차지 구간인 연결. 없으면 nullptr */
    const FROPComboLink* FindChargeLink() const;

    /* 차지 구간이 열려 있고 차지 연결의 입력 키가 떼어져 있으면 그 연결로 넘긴다 */
    void TryChargeCancel();

    /**
     * 공격 방향 모션 워핑 대상(AttackFacingWarpTargetName)을 지정한다. 몽타주를 시작하거나 다음 동작으로 넘어갈 때마다 부른다.
     *  - 잠금 대상이 있으면 그 대상을 따라간다 (서버도 검증된 잠금 대상을 안다)
     *  - 없으면 지금 이동 입력 방향의 먼 지점 (서버는 이동 패킷의 가속도로 같은 값을 안다)
     *  - 둘 다 없으면 대상을 지운다 → 몽타주의 회전 구간은 아무것도 안 하고 앞으로 휘두른다
     * 몽타주의 회전 구간(원작 AllowInput_Rotation → 모션 워핑, Scripts/place_attack_rotate_warp.py)이 이 대상을 쓴다.
     */
    void UpdateAttackFacingWarpTarget();
    void ClearAttackFacingWarpTarget();

protected:
    /* 몽타주 회전 구간 노티파이의 워핑 대상 이름 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Facing")
    FName AttackFacingWarpTargetName = TEXT("AttackFacing");

    /* 질주를 놓은 뒤에도 이 시간(초) 안에 누른 공격은 질주 중에 누른 것으로 본다 (조작 중인 클라이언트의 판정. 원작 값 없음, 추정) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Sprint", meta = (ClampMin = "0.0"))
    float SprintAttackGraceTime = 0.15f;

    /* 서버 검증 허용 시간(초). 발동 요청과 이동 패킷의 도착 순서·간격 차이를 덮도록 SprintAttackGraceTime보다 넉넉하게 둔다.
       넘으면 서버는 일반 공격으로 시작한다 (클라이언트와 시작 동작이 갈림) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Sprint", meta = (ClampMin = "0.0"))
    float ServerSprintAttackTolerance = 0.5f;

    /* 잠금이 아닐 때 입력 방향으로 놓는 목표점까지의 거리 (멀수록 루트 모션 이동에 방향이 덜 흔들린다) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Facing", meta = (ClampMin = "100.0"))
    float InputFacingDistance = 1000.f;

    /* 이보다 작은 가속도는 입력 없음으로 본다 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Facing", meta = (ClampMin = "0.0"))
    float MinInputAcceleration = 10.f;

    /* 페이블 충전 GE (Instant, Fable AddBase, SetByCaller Data.Fable.Gain). 비워 두면 충전하지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Fable")
    TSubclassOf<UGameplayEffect> FableGainEffectClass;

protected:
    /* 이 입력 키가 지금 눌려 있는지 (조작 중인 머신에서만 의미가 있다) */
    bool IsInputHeld(const FGameplayTag& InputTag) const { return HeldInputTags.HasTagExact(InputTag); }

private:
    /* 예약 구간에서 기억해 둔 입력. 그 연결의 적용 구간이 열리면 이 입력으로 넘긴다 */
    FGameplayTag ReservedInputTag;

    /* 지금 눌려 있는 공격 입력들 (조작 중인 머신에서만 의미가 있다).
       누름 / 뗌 입력으로 갱신하고, 발동시킨 입력은 눌린 상태로 시작한다 */
    FGameplayTagContainer HeldInputTags;
};
