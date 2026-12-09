// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_InteractBase.generated.h"

/**
 * 상호작용 Ability 베이스 (LocalPredicted, 게임플레이 이벤트로 발동)
 *
 * 상호작용 입력 Ability(UROPGA_InteractInput)가 보낸 이벤트(Event.Interact.*, Target = 대상)로 발동한다.
 * 자식 클래스는 생성자에서 자기 이벤트 태그를 트리거로 추가하고, OnInteract()를 구현한다.
 *
 *  - 실행 중 State.Action.Interact (공격·무기 교체 등 Ability.Action 차단, 이동 컴포넌트가 걷기 제한·질주/가드 해제)
 *  - bStopMovement면 State.Movement.Immobile도 붙인다 (이동·회전 정지, 몽타주 루트 모션은 적용)
 *  - 조작 중인 클라이언트와 서버가 각각 UROPInteractorComponent::ValidateInteraction으로 대상을 검사한다.
 *    서버에서 실패하면 취소하고, 취소는 클라이언트로 복제된다.

 *  - FacingWarpTargetName(기본 InteractTarget)으로 대상 위치를 모션 워핑 대상에 넣는다 (끝나면 지움).
 *    몽타주에 같은 이름의 회전 전용 워핑 구간을 두면 그 동안 대상 쪽으로 돈다 (양쪽 머신이 같은 계산)
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_InteractBase : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_InteractBase();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:
    /* 검증을 통과한 뒤 호출된다 (조작 중인 클라이언트와 서버 양쪽). 종료는 자식이 책임진다 */
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) {}

    /* 대상이 지금도 유효한지 다시 검사한다 (서버에서 효과를 적용하기 직전 등) */
    bool RevalidateTarget() const;

    AActor* GetInteractTarget() const { return InteractTarget.Get(); }

    /* 발동 이벤트 태그 (예 : Event.Interact.Revive) */
    const FGameplayTag& GetInteractEventTag() const { return InteractEventTag; }

private:
    bool ValidateTarget(const AActor* Target, const FGameplayTag& EventTag, float ExtraDistance) const;

    /* 모션 워핑 대상 지정 / 해제 */
    void SetFacingWarpTarget(const AActor* Target) const;
    void ClearFacingWarpTarget() const;

protected:
    /* 상호작용하는 동안 이동·회전을 멈춘다 (State.Movement.Immobile) */
    UPROPERTY(EditDefaultsOnly, Category = "Interaction")
    bool bStopMovement = true;

    /* 대상 쪽으로 도는 모션 워핑 대상 이름. 몽타주의 회전 전용 워핑 구간(Facing)과 같은 이름. None이면 지정하지 않음 */
    UPROPERTY(EditDefaultsOnly, Category = "Interaction")
    FName FacingWarpTargetName = TEXT("InteractTarget");

    /* 서버 검증 거리 여유 (cm). 지연 동안 위치가 달라진 만큼 허용한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0"))
    float ServerDistanceTolerance = 100.f;

private:
    TWeakObjectPtr<AActor> InteractTarget;
    FGameplayTag InteractEventTag;

    /* bStopMovement로 붙인 Immobile 태그를 떼야 하는지 */
    bool bAddedImmobileTag = false;
};
