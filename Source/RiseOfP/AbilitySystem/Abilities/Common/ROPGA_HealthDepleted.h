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
 *      · 서버가 기절 몽타주 끝 노티파이(Event.Character.Downed.Settled)를 받으면 State.Downed.Settled를 붙인다(효과, 복제).
 *        조작 중인 머신은 그 태그가 붙어 있는 동안 SelfReviveInputConfig를 바인딩한다 → 전용 입력으로 셀프 소생(UROPGA_SelfRevive).
 *        입력은 자기 몽타주가 아니라 서버가 정한 태그를 따른다 (셀프 소생 발동 조건도 같은 태그라 둘이 어긋나지 않는다).
 *        이 Ability가 끝나거나 취소되면(소생·사망) 태그를 떼고 입력을 해제한다.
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
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
    /* 낙하 피해(Damage.Type.Fall)로 쓰러졌고 전용 몽타주가 있으면 그 동작 이름, 아니면 None (일반 쓰러짐 Downed_F / Downed_B) */
    FName ResolveFallDownedActionName() const;

    /* 낙하 피해가 강착지 높이 이상이었는지 (Damage.Type.Fall.Heavy) */
    bool IsHeavyFallDamage() const;

    /* 서버 : 자기 ASC에 Event.Character.Death를 보낸다 (사망 Ability가 이 Ability를 취소할 수 있다) */
    void SendDeathEvent();

    /* 서버 : 출혈 시간 경과 */
    UFUNCTION()
    void OnBleedOut();

    /* 기절 몽타주가 끝남 (노티파이 이벤트). 서버·조작 중인 클라이언트 각각 */
    UFUNCTION()
    void OnDownedSettled(FGameplayEventData Payload);

    /* 기절 몽타주가 끝 노티파이 전에 끊김 (다른 몽타주에 덮임 등). 노티파이가 오지 않으므로 바로 자리 잡음 처리한다 */
    UFUNCTION()
    void OnDownedMontageInterrupted();

    /* 자리 잡음 처리 : 서버가 State.Downed.Settled 효과를 적용한다. 한 번만 */
    void SettleDowned();

    /* 조작 중인 머신 : State.Downed.Settled 태그 변경을 구독 (붙으면 셀프 소생 입력 바인딩, 빠지면 해제) */
    void BindSettledTagEvent();
    void UnbindSettledTagEvent();
    void OnSettledTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 셀프 소생 전용 입력 바인딩 / 해제 (조작 중인 머신) */
    void BindSelfReviveInput();
    void UnbindSelfReviveInput();

    /* 전용 입력을 ASC의 일반 입력 처리로 넘긴다 → 입력 태그가 지정된 Ability(셀프 소생)가 발동 */
    void ForwardSelfReviveInput(const FInputActionValue& InputActionValue, FGameplayTag InInputTag, ETriggerEvent InputTrigger);
    void OnSelfReviveInput_Started(const FInputActionValue& InputActionValue, FGameplayTag InInputTag) { ForwardSelfReviveInput(InputActionValue, InInputTag, ETriggerEvent::Started); }
    void OnSelfReviveInput_Triggered(const FInputActionValue& InputActionValue, FGameplayTag InInputTag) { ForwardSelfReviveInput(InputActionValue, InInputTag, ETriggerEvent::Triggered); }
    void OnSelfReviveInput_Completed(const FInputActionValue& InputActionValue, FGameplayTag InInputTag) { ForwardSelfReviveInput(InputActionValue, InInputTag, ETriggerEvent::Completed); }
    void OnSelfReviveInput_Ongoing(const FInputActionValue& InputActionValue, FGameplayTag InInputTag) { ForwardSelfReviveInput(InputActionValue, InInputTag, ETriggerEvent::Ongoing); }
    void OnSelfReviveInput_Canceled(const FInputActionValue& InputActionValue, FGameplayTag InInputTag) { ForwardSelfReviveInput(InputActionValue, InInputTag, ETriggerEvent::Canceled); }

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

    /* 낙하 피해로 쓰러질 때의 동작 이름 (원작 Land_Die_Light / Land_Die_Heavy). 방향 접미사는 붙이지 않는다.
       강착지 높이 이상이면 Heavy. 몽타주가 없으면 일반 쓰러짐(DownedActionName)을 쓴다.
       몽타주는 일반 쓰러짐과 같은 조건이어야 한다 : 자동 블렌드 아웃 끔 + 끝에 Event.Character.Downed.Settled 노티파이 */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive"))
    FName FallDownedLightActionName = TEXT("Land_Die_Light");

    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive"))
    FName FallDownedHeavyActionName = TEXT("Land_Die_Heavy");

    /* 낙하 쓰러짐 몽타주의 마지막 자세에 맞는 방향. 일어나는 몽타주(GetUp_F / GetUp_B)를 이 값으로 고른다.
       원작 애니의 마지막 자세를 기절 애니와 비교한 값 (2026-12-20) : Land_Die_Light = Downed_B 자세, Land_Die_Heavy = Downed_F 자세 */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive", Categories = "State.FallDirection"))
    FGameplayTag FallDownedLightDirection;

    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive", Categories = "State.FallDirection"))
    FGameplayTag FallDownedHeavyDirection;

    /**
     * 기절 몽타주가 끝난 뒤 조작 중인 클라이언트에 추가하는 입력 설정 (매핑 컨텍스트 + Ability 입력 Input.Ability.SelfRevive).
     * 매핑 우선순위를 높게 두고 상호작용과 같은 키(E)를 쓰면 기절해 있는 동안 그 키가 셀프 소생이 된다.
     * 비우면 셀프 소생 입력 없음
     */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive"))
    TObjectPtr<class UROPInputConfig> SelfReviveInputConfig;

    /**
     * 기절 몽타주가 끝나 자리 잡을 때 서버가 적용하는 효과 (무한 지속, State.Downed.Settled 부여).
     * 효과 태그는 다른 클라이언트에도 복제되어 동료 소생 가능 여부·셀프 소생·HUD 안내가 같은 태그를 본다.
     * 이 Ability가 끝나면 제거한다 (BP GE_DownedSettled : State.Downed가 없어지면 스스로 제거)
     */
    UPROPERTY(EditDefaultsOnly, Category = "Health Depleted|Downed", meta = (EditCondition = "bWaitForRevive"))
    TSubclassOf<class UGameplayEffect> SettledEffectClass;

private:
    /* 발동시킨 이벤트 데이터 (사망 이벤트에 그대로 넘긴다) */
    FGameplayEventData DepletedEventData;

    /* 쓰러진 방향 (State.FallDirection.Front / Back) */
    FGameplayTag FallDirection;

    /* 기절 몽타주가 끝나 자리 잡음 처리를 했는지 */
    bool bSettled = false;

    /* 제자리 기절 태그(State.Downed.InPlace)를 이 Ability가 붙였는지 */
    bool bAddedInPlaceTag = false;

    /* 서버 : 적용한 자리 잡음 효과 */
    FActiveGameplayEffectHandle SettledEffectHandle;

    /* 조작 중인 머신 : State.Downed.Settled 태그 이벤트 핸들 */
    FDelegateHandle SettledTagChangedHandle;

    /* 바인딩한 셀프 소생 입력 핸들 (해제용) */
    TArray<uint32> SelfReviveInputHandles;
};
