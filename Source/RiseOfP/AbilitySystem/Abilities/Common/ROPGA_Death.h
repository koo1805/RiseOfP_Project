// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_Death.generated.h"

/**
 * 사망 Ability (플레이어·몬스터 공통)
 *
 * Event.Character.Death로 발동한다. 이 이벤트는 체력 0 처리 Ability(UROPGA_HealthDepleted)가 보낸다
 * (몬스터 = 체력 0 즉시, 플레이어 = 기절 중 출혈 시간 경과).
 *
 *  1. 발동하면서 하던 행동·모드·다른 반응(기절, 소생 중)을 모두 취소하고, 이후 전부 막는다
 *  2. State.Dead를 붙인다 (ActivationOwnedTags. 이 Ability가 끝나지 않으므로 계속 남고, 다른 클라이언트에도 복제된다)
 *  3. 서버·조작 중인 클라이언트 : 이동을 멈추고 사망 몽타주 재생 (몽타주는 자동 블렌드 아웃을 끄고 마지막 자세로 멈추게 만들 것)
 *  4. 서버 : AI 컨트롤러면 비헤이비어 트리를 멈춘다. DestroyDelay가 0보다 크면 그 시간 뒤 액터를 없앤다 (몬스터)
 *
 * 끝나지 않고 계속 실행 중으로 남는다 (죽은 동안 다른 Ability를 막기 위해).
 * 서버가 발동하고 조작 중인 클라이언트도 실행한다(ServerInitiated) → 본인 화면의 사망 몽타주를 클라이언트 인스턴스가 직접 재생한다.
 *
 * 아직 하지 않는 것 : 캡슐 콜리전 변경(모든 머신에서 State.Dead를 보고 처리할 예정), 래그돌, 플레이어 부활·게임 오버.
 */
UCLASS()
class RISEOFP_API UROPGA_Death : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_Death();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
    /* 남은 속도를 없앤다 (서버·조작 중인 클라이언트). 이동·회전 차단은 이동 컴포넌트가 State.Dead로 한다 */
    void StopAvatarMovement() const;

    /* 서버 : AI 컨트롤러의 비헤이비어 트리를 멈춘다 */
    void StopAILogic() const;

private:
    /* 서 있다가 죽을 때 사망 몽타주의 액션 그룹 동작 이름. 쓰러진 방향 접미사를 붙여 찾는다 (Death_F / Death_B).
       몽타주는 자동 블렌드 아웃을 꺼서 마지막 자세로 멈춰 있게 만들 것. 없으면 몽타주 없이 진행 */
    UPROPERTY(EditDefaultsOnly, Category = "Death")
    FName DeathActionName = TEXT("Death");

    /* 기절 중에 죽을 때(출혈 등) 사망 몽타주의 동작 이름. 접미사를 붙여 찾는다 (DownedDeath_F / DownedDeath_B) */
    UPROPERTY(EditDefaultsOnly, Category = "Death")
    FName DownedDeathActionName = TEXT("DownedDeath");

    /* 사망 후 액터를 없애기까지의 시간 (초, 서버). 0 이하면 없애지 않는다 (플레이어) */
    UPROPERTY(EditDefaultsOnly, Category = "Death")
    float DestroyDelay = 0.f;
};
