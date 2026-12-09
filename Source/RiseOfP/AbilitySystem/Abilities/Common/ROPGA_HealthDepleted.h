// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include "ROPGA_HealthDepleted.generated.h"

/**
 * 체력 0 처리 Ability (플레이어·몬스터 공통)
 *
 * 체력이 0이 되면 AttributeSet이 보내는 Event.Character.Health.Depleted로 발동한다.
 * 어떻게 처리할지는 BP 설정값으로 정한다 (플레이어냐 몬스터냐로 가르지 않는다).
 *
 *  - bWaitForRevive = false (몬스터 기본) : 바로 Event.Character.Death를 보내고 끝난다 → 사망 Ability가 처리.
 *  - bWaitForRevive = true  (플레이어)    : 기절 상태(State.Downed)로 기다린다. 기절 몽타주 Downed_F / Downed_B.
 *      · 소생 → 소생되는 쪽 Ability(UROPGA_Revived)가 이 Ability를 취소한다
 *      · BleedOutTime 경과 → Event.Character.Death를 보내 사망으로 넘긴다
 *
 * State.Downed는 ActivationOwnedTags로 붙는다 (실행 중에만 있고, 끝나거나 취소되면 자동으로 빠진다).
 * 프로젝트 설정 ReplicateActivationOwnedTags(기본 켜짐)로 다른 클라이언트에도 복제된다.
 * 바로 사망하는 설정에서는 같은 프레임 안에 붙었다 빠진다.
 *
 * 쓰러진 방향(State.FallDirection.Front / Back)은 가해자(이벤트의 Instigator) 위치로 정한다.
 *  - 사망 이벤트의 TargetTags에 방향을 싣는다 (기절 중이었으면 State.Downed도) → 사망 Ability가 몽타주를 고른다.
 *  - 기절이면 ASC에도 방향 태그를 붙인다 (로컬, 복제 안 함). 소생 Ability가 일어나는 몽타주를 고를 때 읽고 뗀다.
 *    Ability가 취소되는 순간 떼면 소생 Ability가 읽기 전에 사라지므로 여기서는 떼지 않는다 (다음 발동 때 다시 정한다).
 *
 * 서버가 발동하고 조작 중인 클라이언트도 실행한다(ServerInitiated).
 * GAS는 서버 몽타주를 조작 중인 클라이언트에 복제하지 않으므로, 본인 화면의 기절 몽타주는 클라이언트 쪽 인스턴스가 직접 재생한다.
 * 판정(출혈 사망)은 서버에서만 한다.
 */
UCLASS()
class RISEOFP_API UROPGA_HealthDepleted : public UROPGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGA_HealthDepleted();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

public:
    /* 가해자가 대상의 앞에 있으면 State.FallDirection.Front, 뒤에 있으면 Back (가해자가 없으면 Front) */
    static FGameplayTag ResolveFallDirection(const AActor* Target, const AActor* Instigator);

    /* 동작 이름에 쓰러진 방향 접미사를 붙인다 (Front = _F, Back = _B) */
    static FName MakeDirectionalActionName(const FName& BaseName, const FGameplayTag& InFallDirection);

private:
    /* 서버 : 자기 ASC에 Event.Character.Death를 보낸다 (사망 Ability가 이 Ability를 취소할 수 있다) */
    void SendDeathEvent();

    /* 서버 : 출혈 시간 경과 */
    UFUNCTION()
    void OnBleedOut();

private:
    /* 켜면 기절 상태로 소생을 기다린다 (플레이어). 끄면 바로 사망 (몬스터) */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted")
    bool bWaitForRevive = false;

    /* 소생되지 않으면 사망하는 시간 (초). 0 이하면 시간 제한 없음 */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive"))
    float BleedOutTime = 30.f;

    /* 기절 몽타주의 액션 그룹 동작 이름. 실제로는 쓰러진 방향 접미사를 붙여 찾는다 (Downed_F / Downed_B).
       몽타주는 자동 블렌드 아웃을 꺼서 마지막 자세로 멈춰 있게 만들 것. 없으면 몽타주 없이 진행 */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive"))
    FName DownedActionName = TEXT("Downed");

private:
    /* 발동시킨 이벤트 데이터 (사망 이벤트에 그대로 넘긴다) */
    FGameplayEventData DepletedEventData;

    /* 쓰러진 방향 (State.FallDirection.Front / Back) */
    FGameplayTag FallDirection;
};
