// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include "ROPGA_InteractBase.h"
#include "ROPGA_Revive.generated.h"

/**
 * 소생 Ability (살려 주는 쪽)
 *
 * 기절한 동료가 돌려주는 Event.Interact.Revive로 발동한다 (상호작용 입력 → 이벤트, Target = 기절한 동료).
 *  1. 손 뻗는 몽타주 재생 (액션 그룹 동작 ReviveActionName, 조작 중인 클라이언트 예측 + 서버)
 *  2. 몽타주가 블렌드 아웃되거나 끝나면 종료 (이동 정지가 풀린다). 끊기면 소생하지 않고 취소
 *  3. 서버 : 취소가 아닌 종료 시점에 대상을 다시 검사한 뒤 대상 ASC에 Event.Character.Revive를 보낸다
 *     → 대상의 소생되는 쪽 Ability(UROPGA_Revived)가 체력 회복·일어나기를 한다
 *     (종료가 서버 자기 몽타주 끝이든, 먼저 끝난 클라이언트의 종료 통보든 같은 곳에서 보낸다)
 *
 * 두 사람이 동시에 같은 대상을 살리면, 먼저 보낸 쪽 때문에 대상의 기절이 풀려 두 번째는 다시 검사에서 걸러진다.
 *
 * 비용 : 인게임 GameState의 공용 소생 게이지, 양은 협동 규칙 AllyReviveCost. 소생할 수 있는 단계(탐험·보스전)에서만 발동.
 *  - 발동 전(CheckCost) : 게이지가 모자라면 발동하지 않는다 (조작 중인 클라이언트는 복제된 값으로 미리 막힌다)
 *  - 차감 : 서버가 소생 이벤트를 보내기 직전 (끊겨서 소생하지 않으면 차감하지 않는다)
 */
UCLASS()
class RISEOFP_API UROPGA_Revive : public UROPGA_InteractBase
{
    GENERATED_BODY()

public:
    UROPGA_Revive();

public:
    /* 서버 : 취소가 아닌 종료면 소생 이벤트를 보낸다 (클라이언트가 먼저 끝나 그 종료가 서버 몽타주보다 먼저 와도 소생되게) */
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    /* 소생 단계이고 공용 소생 게이지가 AllyReviveCost 이상인지 확인한다 (인게임 GameState가 없으면 실패) */
    virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

private:
    UFUNCTION()
    void OnReviveMontageFinished();

    UFUNCTION()
    void OnReviveMontageInterrupted();

    /* 서버 : 대상에게 소생 이벤트를 보낸다 (한 번만) */
    void SendReviveEvent();

    /* 서버 : 대상에 "동료가 일으키는 중" 태그를 붙이고 뗀다 (모두에게 복제, 셀프 소생·다른 동료의 소생을 막는다) */
    void MarkTargetBeingRevived(AActor* Target);
    void ClearTargetBeingRevived();

private:
    /* 손 뻗는 몽타주의 액션 그룹 동작 이름 (공용 몽타주 맵의 키). 없으면 몽타주 없이 바로 소생 */
    UPROPERTY(EditDefaultsOnly, Category = "Revive")
    FName ReviveActionName = TEXT("Revive");

    bool bReviveSent = false;

    /* 서버 : "동료가 일으키는 중" 태그를 붙인 대상 ASC (뗄 때 쓴다) */
    TWeakObjectPtr<UAbilitySystemComponent> BeingRevivedTargetASC;
};
