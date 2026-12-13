// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Abilities/GameplayAbility.h>
#include <InputTriggers.h>
#include <StructUtils/InstancedStruct.h>
#include <ActiveGameplayEffectHandle.h>
#include "ROPGameplayAbility.generated.h"

struct FInputActionValue;
struct FGameplayTag;
struct FGameplayEventData;
class UGameplayEffect;
class UAnimMontage;

/* 서버에서 클라이언트 이벤트를 받았을 때 호출되는 델리게이트 (이벤트 태그, 함께 온 데이터) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnAbilityClientEventReceived, const FGameplayTag& /*EventTag*/, const FInstancedStruct& /*Payload*/);

/**
 * 프로젝트 내 GameplayAbility Base 클래스
 */
UCLASS()
class RISEOFP_API UROPGameplayAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
    UROPGameplayAbility();

public:
    /* 발동 직전 : 회복 정지 구간 이벤트 수신을 연결한다 (서버, StaminaRegenBlockEffectClass를 지정한 어빌리티만) */
    virtual void PreActivate(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate, const FGameplayEventData* TriggerEventData = nullptr) override;

public:
    /* Ability 활성화 상태에서 수신받은 입력 처리 */
    virtual void OnNotifyAbilityInput(
        const FInputActionValue& InputActionValue,
        const FGameplayTag& InputTag,
        ETriggerEvent InputTrigger
    );

public:
    /* TryActivateAbility 직전 활성화 트리거가 된 입력 태그 지정 */
    void SetLastActivationInputTag(const FGameplayTag& InputTag);

public:
    /* 종료 시 클라이언트 이벤트 수신 연결과 이 발동 앞으로 보관된 이벤트를 정리한다 */
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

#pragma region[Client Event]
    /*
     * 어빌리티 실행 중 조작 중인 클라이언트가 서버의 같은 어빌리티에 무언가를 알려야 할 때 쓰는 범용 통로.
     * (콤보 넘김, 차지 해제, 방향 전달 등. 엔진의 TargetData 방식을 대신한다)
     *
     *  클라이언트 : SendClientEventToServer(EventTag, Payload)
     *  서버       : OnClientEventReceived에 연결한 뒤 FlushPendingClientEvents() 호출
     *
     * 서버는 받은 값을 그대로 믿지 않고 스스로 검증해야 한다. Payload는 Payload.GetPtr<구조체>()로 꺼내고,
     * 기대한 타입이 아니면(nullptr) 무시한다.
     */
public:
    /* 서버 : 클라이언트 이벤트 수신 델리게이트. 어빌리티 종료 시 자동으로 비워진다 */
    FROPOnAbilityClientEventReceived OnClientEventReceived;

    /* 수신 델리게이트에 연결된 것이 있는지 여부 (ASC가 바로 전달할지 보관할지 판단하는 데 쓴다) */
    bool IsClientEventBound() const;

    /* ASC가 서버에서 받은 클라이언트 이벤트를 전달할 때 호출한다 */
    void ReceiveClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    /* 아래 두 함수는 어빌리티 자신과 그 어빌리티의 AbilityTask가 쓴다 */
public:
    /**
     * 조작 중인 클라이언트에서 서버의 같은 어빌리티로 이벤트를 보낸다.
     * 예측 중인 클라이언트가 아니면(서버 자신, 다른 클라이언트) 아무것도 보내지 않고 false를 반환한다.
     *
     * 예측 구간(FScopedPredictionWindow)이 열려 있으면 그 키를 함께 보내고, 없으면 전송하는 동안만 새로 연다.
     * 전송 뒤에 이어지는 예측 작업(Effect 적용 등)을 같은 키로 묶으려면 호출하는 쪽이 예측 구간을 먼저 열고
     * 그 범위 안에서 이 함수와 예측 작업을 함께 수행한다.
     */
    bool SendClientEventToServer(const FGameplayTag& EventTag, const FInstancedStruct& Payload = FInstancedStruct());

    /**
     * 서버 : 수신 델리게이트를 연결하기 전에 먼저 도착해 보관된 이벤트를 받은 순서대로 전달한다.
     * OnClientEventReceived에 연결한 직후 호출한다.
     */
    void FlushPendingClientEvents();
#pragma endregion

#pragma region[Stamina Regen Block]
    /*
     * 스태미나 회복 정지 구간.
     * 이 어빌리티가 재생한 몽타주에 "Stamina Regen Block (ROP)" 노티파이가 있으면, 그 구간 동안 서버에서
     * 회복 정지 GE(StaminaRegenBlockEffectClass)를 자신에게 적용한다. GE가 State.Stamina.RegenBlock을 부여하고,
     * 회복 GE(GE_StaminaRegen)는 그 태그가 있는 동안 멈춘다.
     *
     *  - 노티파이는 구간 시작 / 끝을 Event.StaminaRegenBlock.Open / Close로 알리기만 한다.
     *  - 이 어빌리티가 지금 재생 중인 몽타주(GetCurrentMontage, PlayMontageAndWait 등으로 재생한 것)가 보낸 구간만 받는다.
     *  - 구간이 닫히거나 어빌리티가 끝나면 GE를 제거한다. (구간 도중에 끊겨도 남지 않는다)
     *  - 한 어빌리티 안에서 몽타주를 바꿔 재생하는 경우(콤보)는 바꾸기 전에 RemoveStaminaRegenBlock()을 부른다.
     *    이전 몽타주가 뒤늦게 보내는 닫힘은 받지 않기 때문이다.
     *
     * StaminaRegenBlockEffectClass를 비워 두면 구간을 무시한다 (수신 연결도 하지 않는다).
     */
protected:
    /* 적용해 둔 회복 정지 GE 제거 (없으면 아무것도 하지 않는다) */
    void RemoveStaminaRegenBlock();

private:
    /* 회복 정지 구간 노티파이 이벤트 (서버, Event.StaminaRegenBlock.Open / Close) */
    void OnStaminaRegenBlockEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

    /* 회복 정지 구간 이벤트 수신 연결 / 해제 (서버) */
    void BindStaminaRegenBlockEvent();
    void UnbindStaminaRegenBlockEvent();

protected:
    /* 몽타주의 회복 정지 구간 동안 적용할 GE (무한 지속, State.Stamina.RegenBlock 부여) */
    UPROPERTY(EditDefaultsOnly, Category = "Stamina")
    TSubclassOf<UGameplayEffect> StaminaRegenBlockEffectClass;

private:
    /* 지금 적용 중인 회복 정지 GE (서버) */
    FActiveGameplayEffectHandle StaminaRegenBlockHandle;

    /* 회복 정지 구간 이벤트 수신 연결 (서버) */
    FDelegateHandle StaminaRegenBlockEventHandle;
#pragma endregion

#pragma region[Action Montage]
protected:
    /**
     * 아바타의 액션 그룹 컴포넌트에서 동작 이름에 해당하는 몽타주를 찾는다. 없으면 nullptr.
     * (현재 액션 그룹 → 공용 몽타주 순으로 찾는다. 무기에 따라 같은 동작 이름이 다른 몽타주가 된다)
     */
    UAnimMontage* FindActionMontage(const FName& ActionName) const;
#pragma endregion

public:
    FORCEINLINE ETriggerEvent GetActivateInputTrigger() const
    {
        return ActivateInputTrigger;
    }

    FORCEINLINE ETriggerEvent GetInputPressedTrigger() const
    {
        return InputPressedTrigger;
    }

    FORCEINLINE ETriggerEvent GetInputReleasedTrigger() const
    {
        return InputReleasedTrigger;
    }

    FORCEINLINE bool ShouldActivateWithInputEvent() const
    {
        return bActivateWithInputEvent;
    }

protected:
    void SetActivateWithInputEvent(bool bEnable) { bActivateWithInputEvent = bEnable; }
    void SetActivateInputTrigger(ETriggerEvent InputTrigger);
    void SetPressedInputTrigger(ETriggerEvent InputTrigger);
    void SetReleasedInputTrigger(ETriggerEvent InputTrigger);

protected:
    FORCEINLINE const FGameplayTag& GetLastActivationInputTag() const
    {
        return LastActivationInputTag;
    }

    /* AbilitySystemComponent 내 Tag 지정 여부 반환 */
    bool HasMatchingGameplayTag(const FGameplayTag& Tag) const;

private:
    /* Ability 활성화 트리거가 된 Input Tag */
    UPROPERTY(Transient)
    FGameplayTag LastActivationInputTag;

private:
    /* 해당 Ability가 활성화되기 위한 입력 트리거 조건 */
    UPROPERTY(EditDefaultsOnly, Category = "Input")
    ETriggerEvent ActivateInputTrigger = ETriggerEvent::None;

    /* 해당 Ability에서 InputPressed로 처리할 입력 트리거 조건 */
    UPROPERTY(EditDefaultsOnly, Category = "Input")
    ETriggerEvent InputPressedTrigger = ETriggerEvent::Started;

    /* 해당 Ability에서 InputReleased로 처리할 입력 트리거 조건 */
    UPROPERTY(EditDefaultsOnly, Category = "Input")
    ETriggerEvent InputReleasedTrigger = ETriggerEvent::Completed;

    /**
     * 켜면 입력으로 발동할 때 TryActivateAbility 대신 이벤트 데이터와 함께 발동한다
     * (UAbilitySystemComponent::TriggerAbilityFromGameplayEvent, 이벤트 태그 = 발동시킨 입력 태그).
     * 이벤트 데이터는 발동 요청과 같은 RPC로 서버에 전달되므로, 서버의 ActivateAbility도
     * TriggerEventData->EventTag로 어떤 입력으로 발동됐는지 알 수 있다.
     * 입력 태그를 여러 개 받고 입력에 따라 시작이 달라지는 어빌리티(콤보 공격 등)에서 켠다.
     * 서버는 받은 태그가 이 어빌리티에 지정된 입력 태그인지 확인해야 한다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Input")
    bool bActivateWithInputEvent = false;
};
