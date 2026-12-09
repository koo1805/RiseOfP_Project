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

protected:
    virtual void OnInteract(AActor* Target, const FGameplayEventData& EventData) override;

private:
    UFUNCTION()
    void OnReviveMontageFinished();

    UFUNCTION()
    void OnReviveMontageInterrupted();

    /* 서버 : 대상에게 소생 이벤트를 보낸다 (한 번만) */
    void SendReviveEvent();

private:
    /* 손 뻗는 몽타주의 액션 그룹 동작 이름 (공용 몽타주 맵의 키). 없으면 몽타주 없이 바로 소생 */
    UPROPERTY(EditDefaultsOnly, Category = "Revive")
    FName ReviveActionName = TEXT("Revive");

    bool bReviveSent = false;
};
