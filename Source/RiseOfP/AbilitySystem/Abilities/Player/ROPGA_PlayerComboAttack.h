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

protected:
    virtual FGameplayTag GetStartInputTag(const FGameplayEventData* TriggerEventData) const override;
    virtual void OnComboAdvanced(const FName& NewAction) override;

    /* 입력 구간이 열림. 차지 구간이면 차지 취소를 검사하고, 기억해 둔 입력의 적용 구간이면 넘긴다 */
    virtual void OnInputWindowOpened(const FGameplayTag& WindowTag) override;

private:
    /* 키를 눌렀을 때의 처리 (바로 넘김 / 예약 / 무시) */
    void HandleInputPressed(const FGameplayTag& InputTag);

    /* 누른 입력으로 넘길 연결 : 현재 동작에서 입력이 같고 적용 구간이 차지 구간이 아닌 연결. 없으면 nullptr */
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

    /* 잠금이 아닐 때 입력 방향으로 놓는 목표점까지의 거리 (멀수록 루트 모션 이동에 방향이 덜 흔들린다) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Facing", meta = (ClampMin = "100.0"))
    float InputFacingDistance = 1000.f;

    /* 이보다 작은 가속도는 입력 없음으로 본다 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Facing", meta = (ClampMin = "0.0"))
    float MinInputAcceleration = 10.f;

private:
    /* 예약 구간에서 기억해 둔 입력. 그 연결의 적용 구간이 열리면 이 입력으로 넘긴다 */
    FGameplayTag ReservedInputTag;

    /* 지금 눌려 있는 공격 입력들 (조작 중인 머신에서만 의미가 있다).
       누름 / 뗌 입력으로 갱신하고, 발동시킨 입력은 눌린 상태로 시작한다 */
    FGameplayTagContainer HeldInputTags;
};
