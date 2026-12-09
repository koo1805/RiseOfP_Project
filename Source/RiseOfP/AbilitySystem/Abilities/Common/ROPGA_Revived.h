// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_Revived.generated.h"

class UGameplayEffect;

/**
 * 소생되는 쪽 Ability (기절한 캐릭터)
 *
 * 살려 주는 쪽(소생 Ability)이 기절한 캐릭터의 ASC로 보내는 Event.Character.Revive로 발동한다.
 * 소생을 하나의 Ability로 두어, 동료 소생 외의 방법(아이템, 기믹, 디버그 명령 등)도 이 이벤트만 보내면 같은 흐름을 탄다.
 *
 *  1. 발동하면서 체력 0 처리 Ability(Ability.HealthDepleted)를 취소한다 → State.Downed가 빠진다
 *  2. 서버 : 체력 회복 GE 적용
 *  3. 서버·조작 중인 클라이언트 : 일어나는 몽타주 재생 (일어나는 동안 행동 차단)
 *  4. 서버 : 몽타주가 끝나면 종료
 *
 * 서버가 발동하고 조작 중인 클라이언트도 실행한다(ServerInitiated) → 본인 화면의 일어나는 몽타주를 클라이언트 인스턴스가 직접 재생한다.
 * (클라이언트 쪽 발동은 태그 조건을 다시 검사하지 않고 서버 결정을 따른다)
 */
UCLASS()
class RISEOFP_API UROPGA_Revived : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_Revived();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

private:
    /* 서버 : 일어나는 몽타주가 끝남 → 종료 */
    UFUNCTION()
    void OnGetUpMontageFinished();

private:
    /* 소생 시 적용할 체력 회복 Effect (Instant. 예 : Health Override = MaxHealth × 0.3, Attribute Based) */
    UPROPERTY(EditDefaultsOnly, Category = "Revived")
    TSubclassOf<UGameplayEffect> ReviveEffectClass;

    /* 일어나는 몽타주의 액션 그룹 동작 이름. 쓰러진 방향 접미사를 붙여 찾는다 (GetUp_F / GetUp_B). 없으면 회복만 하고 바로 종료 */
    UPROPERTY(EditDefaultsOnly, Category = "Revived")
    FName GetUpActionName = TEXT("GetUp");
};
