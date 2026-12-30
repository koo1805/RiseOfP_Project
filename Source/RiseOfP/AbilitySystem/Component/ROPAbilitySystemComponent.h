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
    
    /* 입력 없이(UI 등) 이 입력 태그의 어빌리티를 발동한다. 발동 요청에 실을 값은 부르는 쪽이 정한다.
     * SetActivateWithInputEvent를 켠 어빌리티만 된다. 발동했으면 true */
    bool TryActivateAbilityWithTargetData(const FGameplayTag& InputTag, const FGameplayAbilityTargetDataHandle& TargetData);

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

#pragma region[Ability Server Event]
public:
    /**
     * 위 Ability Client Event의 반대 방향 : 실행 중인 어빌리티가 서버에서 조작 중인 클라이언트의 같은 어빌리티로 이벤트를 보낸다.
     * 어빌리티에서는 이 함수 대신 UROPGameplayAbility::SendServerEventToClient를 쓴다.
     */
    void SendAbilityServerEvent(
        const FGameplayAbilitySpecHandle& AbilityHandle,
        const FPredictionKey& ActivationPredictionKey,
        const FGameplayTag& EventTag,
        const FInstancedStruct& Payload
    );

    /* 보관 중인 서버 이벤트 중 해당 어빌리티 발동 앞으로 온 것을 받은 순서대로 꺼낸다 (조작 중인 클라이언트 전용) */
    void TakePendingAbilityServerEvents(
        const FGameplayAbilitySpecHandle& AbilityHandle,
        const FPredictionKey& ActivationPredictionKey,
        TArray<FROPPendingAbilityClientEvent>& OutEvents
    );

    /* 보관 중인 서버 이벤트 중 해당 어빌리티 발동 앞으로 온 것을 버린다 (조작 중인 클라이언트 전용, 어빌리티 종료 시) */
    void ClearPendingAbilityServerEvents(
        const FGameplayAbilitySpecHandle& AbilityHandle,
        const FPredictionKey& ActivationPredictionKey
    );

private:
    /* 서버 -> 조작 중인 클라이언트 : 어빌리티 서버 이벤트 */
    UFUNCTION(Client, Reliable)
    void ClientSendAbilityServerEvent(
        FGameplayAbilitySpecHandle AbilityHandle,
        FPredictionKey ActivationPredictionKey,
        FGameplayTag EventTag,
        const FInstancedStruct& Payload
    );

    /* 유효 시간이 지난 보관 서버 이벤트 삭제 (유효 시간·개수 제한은 클라이언트 이벤트와 같은 값을 쓴다) */
    void RemoveExpiredPendingAbilityServerEvents();

private:
    /* 클라이언트가 받았지만 아직 전달하지 못한 서버 이벤트들 (받을 어빌리티가 수신 델리게이트를 연결하기 전에 도착한 것).
       보관 구조체는 클라이언트 이벤트와 같은 것을 쓴다 (EventPredictionKey는 쓰지 않는다) */
    UPROPERTY(Transient)
    TArray<FROPPendingAbilityClientEvent> PendingAbilityServerEvents;
#pragma endregion

#pragma region[Input Window]
public:
    /**
     * 실행 중인 어빌리티 중 그 입력 구간이 지금 열려 있는 것이 있는지.
     * (구간 상태는 각 어빌리티의 구간 추적 태스크가 갖는다. UROPGameplayAbility::IsInputWindowOpen)
     * 서버와 클라이언트가 각자 자기 몽타주 기준으로 답한다.
     */
    bool IsAbilityInputWindowOpen(const FGameplayTag& WindowTag) const;

    /**
     * 실행 중인 어빌리티의 입력 구간이 열렸다 (구간 추적 태스크가 알린다).
     * 서버 : 구간이 열리기를 기다리며 보관된 발동 요청이 있으면 다시 확인한다.
     *        (클라이언트의 발동 요청이 서버의 구간 시작보다 조금 먼저 도착한 경우)
     * 조종하는 머신 : 기억해 둔 선입력이 있으면 다시 발동을 시도한다 (Reserved Input)
     */
    void NotifyAbilityInputWindowOpened(const FGameplayTag& WindowTag);
#pragma endregion

#pragma region[Cancel For Activation]
    /*
     * 어빌리티가 발동하면서 다른 어빌리티를 끊는 동안(CancelAbilitiesWithTag)임을 표시한다.
     *
     * 조작 중인 클라이언트는 이렇게 끊기는 어빌리티의 취소를 서버에 따로 알리지 않는다 (UROPGameplayAbility::CancelAbility).
     * 서버도 같은 어빌리티를 발동하면서 스스로 끊기 때문이다. 따로 알리면 그 취소가 발동 요청과 별개로 처리돼서,
     * 서버가 발동 요청을 잠시 보관하는 사이(구간이 아직 안 열림) 끊길 어빌리티가 먼저 취소된다.
     * 그러면 보관된 요청이 "끊기 전 상태"를 못 보고 발동해서 클라이언트와 다른 동작으로 시작한다
     * (회피를 끊고 나가는 공격이 대시 공격이 아니라 1타로 시작).
     */
public:
    virtual void ApplyAbilityBlockAndCancelTags(const FGameplayTagContainer& AbilityTags, UGameplayAbility* RequestingAbility, bool bEnableBlockTags, const FGameplayTagContainer& BlockTags, bool bExecuteCancelTags, const FGameplayTagContainer& CancelTags) override;

    FORCEINLINE bool IsCancellingAbilitiesForActivation() const
    {
        return CancelForActivationDepth > 0;
    }

private:
    int32 CancelForActivationDepth = 0;
#pragma endregion

#pragma region[Reserved Input]
    /*
     * 선입력 예약 (조종하는 머신).
     *
     * 다른 어빌리티를 끊고 발동하는 어빌리티(회피, 콤보 공격)의 입력이 들어왔는데 아직 발동할 수 없을 때,
     * 실행 중인 어빌리티의 예약 구간(InputWindow.Reserve)이 열려 있으면 그 입력을 기억한다.
     * 실행 중인 어빌리티의 입력 구간이 열릴 때마다 다시 발동을 시도하고, 발동되면 비운다.
     *
     *  - 기억하는 입력은 하나뿐이다 (마지막에 누른 것). 다른 어빌리티 입력이 들어오면 버린다.
     *  - 예약 구간이 더 이상 열려 있지 않거나 ReservedInputLifetime이 지나면 버린다.
     *  - 같은 어빌리티 안에서 이어 가는 입력(콤보의 다음 타, 회피 중 다시 회피)은 그 어빌리티가 직접 기억한다.
     */
public:
    /* 그 입력 키가 지금 눌려 있는지 (조종하는 머신). 선입력으로 늦게 발동한 어빌리티가 키를 이미 뗐는지 알 때 쓴다 */
    bool IsInputHeld(const FGameplayTag& InputTag) const { return HeldInputTags.HasTagExact(InputTag); }

private:
    /* 입력으로 어빌리티 발동을 시도한다 (입력 처리와 예약 재시도가 같이 쓴다). 발동됐으면 true */
    bool TryActivateAbilityByInput(FGameplayAbilitySpec& Spec, const UROPGameplayAbility& Ability, const FGameplayTag& InputTag);

    /* 측정 로그 (ROP.Debug.ComboNet) : 입력으로 발동하지 못한 이유를 찍는다 (발동 조건 / 이벤트 응답 / 막힌 태그 / 실행 중인 어빌리티) */
    void LogAbilityInputFailure(const FGameplayAbilitySpec& Spec, const UROPGameplayAbility& Ability, const FGameplayTag& InputTag) const;

    /* 측정 로그용 : 지금 실행 중인 어빌리티 이름 목록 */
    FString DescribeActiveAbilities() const;

    /* 기억해 둔 입력으로 다시 발동을 시도한다 (입력 구간이 열릴 때) */
    void RetryReservedInput();

    /* 기억해 둔 입력을 버린다 */
    void ClearReservedInput();

private:
    /* 기억해 둔 입력 (없으면 비어 있다) */
    FGameplayTag ReservedInputTag;

    /* 입력을 기억한 시각 (월드 시간, 초) */
    double ReservedInputTime = 0.0;

    /* 지금 눌려 있는 입력들. 누르고 뗀 것을 어빌리티 실행 여부와 상관없이 기록한다 */
    FGameplayTagContainer HeldInputTags;

    /* 기억해 둔 입력을 유지하는 최대 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "Reserved Input", meta = (ClampMin = "0.0"))
    float ReservedInputLifetime = 2.f;
#pragma endregion

#pragma region[Pending Activation]
    /*
     * 일찍 도착한 발동 요청 보관 (서버).
     *
     * 정상 종료를 서버가 스스로 정하는 어빌리티(UROPGameplayAbility::bServerDrivenEnd)는 클라이언트가 먼저 끝낸다.
     * 클라이언트가 끝낸 직후 보낸 다음 발동 요청은 서버의 그 어빌리티가 아직 끝나기 전에 도착할 수 있고,
     * 그대로 처리하면 "실행 중이라 발동 불가"로 거절된다.
     * 그런 요청은 잠시 보관했다가, 어빌리티가 끝나는 즉시(UROPGameplayAbility::EndAbility) 평소 경로로 발동한다.
     * 실행 중인 어빌리티의 입력 구간이 열릴 때도 다시 확인한다 (NotifyAbilityInputWindowOpened).
     * 구간이 열려야 발동할 수 있는 요청(캔슬)이 서버의 구간 시작보다 먼저 도착한 경우를 위한 것이다.
     * PendingActivationWaitTime 안에 끝나지 않으면 평소 경로로 넘겨 엔진이 클라이언트에 실패를 알리게 한다.
     */
public:
    /* 보관 중인 발동 요청 중 이제 발동할 수 있거나 대기 시간이 지난 것을 받은 순서대로 처리한다 (서버) */
    void ActivatePendingAbilityActivations();

protected:
    virtual void InternalServerTryActivateAbility(FGameplayAbilitySpecHandle AbilityToActivate, bool InputPressed, const FPredictionKey& PredictionKey, const FGameplayEventData* TriggerEventData) override;

private:
    /* 이 발동 요청을 보관해야 하는지 (지금은 발동할 수 없고, 서버가 스스로 끝내는 어빌리티가 실행 중) */
    bool ShouldHoldAbilityActivation(const FGameplayAbilitySpecHandle& AbilityHandle, const FGameplayEventData* TriggerEventData) const;

    /* 정상 종료를 서버가 정하는 어빌리티가 실행 중인지 */
    bool HasActiveServerDrivenEndAbility() const;

    /* 가장 오래된 보관 요청의 대기 시간이 끝날 때 다시 확인하도록 타이머를 맞춘다 */
    void UpdatePendingActivationTimer();

private:
    /* 서버가 받았지만 아직 발동하지 못한 발동 요청들 (받은 순서) */
    UPROPERTY(Transient)
    TArray<FROPPendingAbilityActivation> PendingAbilityActivations;

    /* 발동 요청을 보관하는 최대 시간(초) */
    UPROPERTY(EditDefaultsOnly, Category = "Pending Activation", meta = (ClampMin = "0.0"))
    float PendingActivationWaitTime = 0.2f;

    /* 보관할 수 있는 발동 요청 수. 넘으면 보관하지 않고 바로 처리한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Pending Activation", meta = (ClampMin = "1"))
    int32 MaxPendingActivations = 4;

    FTimerHandle PendingActivationTimerHandle;

    /* 보관 요청을 처리하는 중 (처리 도중 끝난 어빌리티가 다시 처리를 부르지 않게) */
    bool bActivatingPendingActivations = false;
#pragma endregion

#pragma region[Move Cancel]
public:
    /* 이동 허용 구간(InputWindow.Allow.Move)이 열려 있는 실행 중 어빌리티를 끝낸다. 하나라도 끝냈으면 true.
       이동 컴포넌트가 부른다 : 조작 중인 머신은 이동 입력이 있는 이동 직전에, 서버는 MoveCancel 플래그가 실린 이동 직전에 */
    bool EndAbilitiesInMoveWindow();

    /* 가드 구간(InputWindow.Apply.Guard)이 열려 있고 가드로 끊을 수 있는(CanEndByGuardInput) 실행 중 어빌리티를 끝낸다. 하나라도 끝냈으면 true.
       기억해 둔 선입력(회피 / 공격 / 페이블)이 곧 나갈 수 있으면 끝내지 않는다 : 선입력이 가드보다 먼저다.
       이동 컴포넌트가 부른다 (조작 중인 머신은 가드 키가 눌린 이동 직전에, 서버는 GuardCancel 플래그가 실린 이동 직전에) */
    bool EndAbilitiesInGuardWindow();

private:
    /* 기억해 둔 선입력이 아직 유효하고 그 어빌리티의 비용(스태미나 등)도 낼 수 있는지. 선입력은 조작 중인 머신에만 있다 (서버는 항상 false) */
    bool HasUsableReservedInput() const;
#pragma endregion

#pragma region[Stamina Exhaust Grace]
    /*
     * 스태미나 소진 직후 유예 (서버).
     *
     * 클라이언트는 복제된 스태미나 값으로 "쓸 수 있다"를 판단하고 요청을 보낸다.
     * 서버에서 스태미나가 막 0이 된 순간에는 클라이언트가 아직 그 사실을 모르므로,
     * 그때 보낸 요청(발동 / 콤보 넘김 / 회피 이어 가기)을 서버가 스태미나 부족으로 거절하면 클라이언트만 다음 동작을 시작한 상태가 된다.
     * 그래서 0이 된 뒤 StaminaExhaustGraceTime 동안은 원격 클라이언트의 요청을 스태미나가 남아 있는 것으로 받아 준다.
     * (받아 준 동작의 소모는 그대로 적용되고 스태미나는 0에서 멈춘다)
     */
public:
    /* 스태미나가 양수에서 0이 됐다고 알린다 (서버, AttributeSet이 부른다) */
    void NotifyStaminaExhausted();

    /* 스태미나가 0이 된 직후의 유예 시간 안인지 (서버가 원격 클라이언트의 캐릭터를 검사할 때만 참이 될 수 있다) */
    bool IsInStaminaExhaustGrace() const;

private:
    /* 스태미나가 0이 된 뒤 원격 클라이언트의 요청을 받아 주는 시간(초). 왕복 지연보다 조금 길게 잡는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Stamina Exhaust Grace", meta = (ClampMin = "0.0"))
    float StaminaExhaustGraceTime = 0.4f;

    /* 마지막으로 스태미나가 0이 된 시각 (서버 월드 시각, 없으면 음수) */
    double StaminaExhaustedTime = -1.0;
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
