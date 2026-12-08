// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystemComponent.h>
#include <GameplayTagContainer.h>
#include <InputTriggers.h>
#include <StructUtils/InstancedStruct.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include "ROPAbilitySystemComponent.generated.h"

struct FInputActionValue;
struct FROPAbilityGrantInfo;
struct FROPApplyGameplayEffectInfo;

/**
 * 플레이어 및 캐릭터의 Gameplay Ability를 관리하는 AbilitySystemComponent.
 *
 * 캐릭터에 부여되는 Ability 실행과 상태 관리를 담당한다.
 * 플레이어의 경우 입력 태그를 기반으로 GameplayAbility의 활성화 및 입력 이벤트를 처리한다.
 *
 */

UCLASS()
class RISEOFP_API UROPAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()
	
public:
    /* Ability Grant Info로부터 Ability 부여 */
    const FGameplayAbilitySpecHandle GrantAbilityFromInfo(
        const FROPAbilityGrantInfo& AbilityGrantInfo,
        int32 InInputID = INDEX_NONE,
        UObject* InSourceObject = nullptr
    );

    /* Apply GameplayEffect Info로부터 GameplayEffect 적용 */
    const FActiveGameplayEffectHandle ApplyGameplayEffectFromInfo(
        const FROPApplyGameplayEffectInfo& ApplyGameplayEffectInfo
    );

    /* Ability에 대한 입력 처리 */
    void OnAbilityInput(
        const FInputActionValue& InputActionValue,
        FGameplayTag InputTag,
        ETriggerEvent InputTrigger
    );

#pragma region[Ability Client Event]
public:
    /**
     * 실행 중인 어빌리티가 조작 중인 클라이언트에서 서버의 같은 어빌리티로 이벤트를 보낸다.
     * 어빌리티에서는 이 함수 대신 UROPGameplayAbility::SendClientEventToServer를 쓴다.
     *
     * 호출 시점의 ScopedPredictionKey를 함께 보내므로, 호출하는 쪽이 예측 구간(FScopedPredictionWindow)을 열어 둔 상태여야 한다.
     * 서버는 그 키로 예측 구간을 연 상태에서 어빌리티에 전달한다.
     */
    void SendAbilityClientEvent(
        const FGameplayAbilitySpecHandle& AbilityHandle,
        const FPredictionKey& ActivationPredictionKey,
        const FGameplayTag& EventTag,
        const FInstancedStruct& Payload
    );

    /* 보관 중인 이벤트 중 해당 어빌리티 발동 앞으로 온 것을 받은 순서대로 꺼낸다 (서버 전용) */
    void TakePendingAbilityClientEvents(
        const FGameplayAbilitySpecHandle& AbilityHandle,
        const FPredictionKey& ActivationPredictionKey,
        TArray<FROPPendingAbilityClientEvent>& OutEvents
    );

    /* 보관 중인 이벤트 중 해당 어빌리티 발동 앞으로 온 것을 버린다 (서버 전용, 어빌리티 종료 시) */
    void ClearPendingAbilityClientEvents(
        const FGameplayAbilitySpecHandle& AbilityHandle,
        const FPredictionKey& ActivationPredictionKey
    );

private:
    /* 클라이언트 -> 서버 : 어빌리티 클라이언트 이벤트 */
    UFUNCTION(Server, Reliable)
    void ServerSendAbilityClientEvent(
        FGameplayAbilitySpecHandle AbilityHandle,
        FPredictionKey ActivationPredictionKey,
        FGameplayTag EventTag,
        const FInstancedStruct& Payload,
        FPredictionKey EventPredictionKey
    );

    /* 유효 시간이 지난 보관 이벤트 삭제 */
    void RemoveExpiredPendingAbilityClientEvents();

private:
    /* 서버가 받았지만 아직 전달하지 못한 클라이언트 이벤트들 */
    UPROPERTY(Transient)
    TArray<FROPPendingAbilityClientEvent> PendingAbilityClientEvents;

    /* 전달하지 못한 클라이언트 이벤트를 보관하는 최대 시간(초). 지나면 버린다 */
    UPROPERTY(EditDefaultsOnly, Category = "Ability Client Event", meta = (ClampMin = "0.0"))
    float PendingClientEventLifetime = 5.f;

    /* 보관할 수 있는 클라이언트 이벤트 수. 넘으면 가장 오래된 것부터 버린다 */
    UPROPERTY(EditDefaultsOnly, Category = "Ability Client Event", meta = (ClampMin = "1"))
    int32 MaxPendingClientEvents = 16;
#pragma endregion

private:
    /* 활성화된 Ability Instance들에게 들어온 입력 정보 전달 */
    void NotifyInputToActiveAbility(
        FGameplayAbilitySpec& Spec,
        const FInputActionValue& InputActionValue,
        const FGameplayTag& InputTag,
        ETriggerEvent InputTrigger
    );
};
