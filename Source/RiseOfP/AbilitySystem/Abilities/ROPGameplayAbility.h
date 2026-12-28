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

/* 조작 중인 클라이언트에서 서버 이벤트를 받았을 때 호출되는 델리게이트 (이벤트 태그, 함께 온 데이터) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnAbilityServerEventReceived, const FGameplayTag& /*EventTag*/, const FInstancedStruct& /*Payload*/);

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

    /**
     * 입력으로 발동하기 직전, 발동 요청에 실어 보낼 이벤트 데이터를 채운다 (bActivateWithInputEvent를 켠 어빌리티만 불린다).
     * 조작 중인 머신에서 불리고, 채운 값은 발동 요청과 같은 RPC로 서버에 전달되어 서버의 ActivateAbility도
     * 같은 TriggerEventData를 받는다. 발동하는 순간 클라이언트만 아는 값(입력 방향 등)을 서버와 맞출 때 쓴다.
     *
     *  - 아직 발동 전이라 인스턴스가 아니라 CDO에서 불린다. 멤버 상태를 쓰지 말고 넘겨받은 ActorInfo만 쓴다.
     *  - EventTag(발동시킨 입력 태그), Instigator, Target은 ASC가 이미 채워 두었다.
     *  - 서버는 받은 값을 그대로 믿지 않고 범위를 확인해야 한다.
     */
    virtual void FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo, FGameplayEventData& EventData) const {}

public:
    /* 다른 어빌리티가 발동하면서 이 어빌리티를 끊는 경우, 조작 중인 클라이언트는 취소를 서버에 알리지 않는다.
       (서버도 그 어빌리티를 발동하면서 스스로 끊는다. UROPAbilitySystemComponent, Cancel For Activation) */
    virtual void CancelAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateCancelAbility) override;

    /* 종료 시 클라이언트 이벤트 수신 연결과 이 발동 앞으로 보관된 이벤트를 정리한다 */
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

#pragma region[Input Window]
    /*
     * 입력 구간 조회.
     * 몽타주의 입력 구간(Input Window (ROP) 노티파이)을 추적하는 어빌리티는 이 함수를 재정의해서
     * "지금 그 구간이 열려 있는지"를 알려 준다. 추적하지 않는 어빌리티는 항상 false.
     *
     * 다른 어빌리티가 이 어빌리티를 끊고 들어와도 되는지 판단할 때 쓴다 (공격 중 회피 구간 등).
     * 실행 중인 모든 어빌리티를 대상으로 물으려면 UROPAbilitySystemComponent::IsAbilityInputWindowOpen을 쓴다.
     */
public:
    virtual bool IsInputWindowOpen(const FGameplayTag& WindowTag) const { return false; }
#pragma endregion

#pragma region[Reserved Input]
    /*
     * 선입력 예약 (다른 어빌리티를 끊고 발동하는 어빌리티용).
     *
     * 실행 중인 어빌리티의 예약 구간(InputWindow.Reserve)에서 이 어빌리티의 입력이 들어왔는데 아직 발동할 수 없으면
     * (캔슬 구간이 아직 안 열림), ASC가 그 입력을 기억했다가 입력 구간이 열릴 때 다시 발동을 시도한다.
     * (UROPAbilitySystemComponent, Reserved Input. 조종하는 머신에서만 동작한다)
     *
     * 같은 어빌리티 안에서 이어 가는 입력의 예약(콤보의 다음 타, 회피 중 다시 회피)은 그 어빌리티가 직접 기억한다.
     * ASC가 다른 입력을 새로 예약하면 ClearReservedInput으로 그 기억을 버리게 한다 (마지막에 누른 입력만 남긴다).
     */
public:
    FORCEINLINE bool ShouldReserveInputWhenBlocked() const
    {
        return bReserveInputWhenBlocked;
    }

    /* 이 어빌리티가 기억해 둔 선입력을 버린다 (기억하는 어빌리티가 재정의한다) */
    virtual void ClearReservedInput() {}

protected:
    void SetReserveInputWhenBlocked(bool bEnable) { bReserveInputWhenBlocked = bEnable; }

private:
    /* 발동이 막혔을 때, 실행 중인 어빌리티의 예약 구간이 열려 있으면 ASC가 이 입력을 기억했다가 다시 시도한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Input")
    bool bReserveInputWhenBlocked = false;
#pragma endregion

#pragma region[Cancel Window]
    /*
     * 캔슬 구간 : 다른 어빌리티가 실행 중이어도, 그 어빌리티의 입력 구간이 열려 있으면 끊고 발동한다.
     * (공격 중 회피 구간에서 회피, 회피 중 공격 구간에서 공격 등. 서로 다른 어빌리티 사이의 전환에 쓴다.
     *  같은 어빌리티가 몽타주만 바꿔 이어 가는 경우(콤보 넘김, 회피 중 다시 회피)는 그 어빌리티가 입력을 받아 직접 처리한다)
     *
     *  - ActivationCancelWindowTags : 이 입력 구간 중 하나라도 열려 있을 때 (실행 중인 어빌리티 중 하나라도. UROPAbilitySystemComponent::IsAbilityInputWindowOpen)
     *  - CancelWindowBypassTags    : ActivationBlockedTags에 걸리더라도 통과시킬 캐릭터 태그 (그 구간을 가진 어빌리티가 붙이는 상태 태그)
     *
     * 통과시키는 것은 "발동을 막는 태그" 하나뿐이다. 실행 중인 어빌리티를 실제로 끊는 것은 엔진의
     * CancelAbilitiesWithTag로 한다 (발동할 때 그 태그의 어빌리티를 취소. 클라이언트 예측과 서버가 같은 방식으로 처리한다).
     *
     * 서버 : 클라이언트의 발동 요청이 서버의 구간 시작보다 조금 먼저 도착하면 아직 발동할 수 없다.
     *        ASC가 요청을 잠시 보관했다가 구간이 열리면 발동한다 (UROPAbilitySystemComponent, Pending Activation).
     */
public:
    virtual bool DoesAbilitySatisfyTagRequirements(const UAbilitySystemComponent& AbilitySystemComponent, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
    void SetActivationCancelWindow(const FGameplayTagContainer& WindowTags, const FGameplayTagContainer& BypassTags);

    /* 캔슬 구간으로 지정한 입력 구간 중 하나라도 지금 열려 있는지 */
    bool IsActivationCancelWindowOpen(const UAbilitySystemComponent& AbilitySystemComponent) const;

private:
    /* 캔슬 구간이 열려 있을 때의 태그 조건 검사 (통과시킬 태그를 뺀 캐릭터 태그로 다시 검사한다).
       MissingOwnedTags : 캐릭터 태그에 더해서 볼 태그 (CollectMissingActivationOwnedTags) */
    bool SatisfiesTagRequirementsInCancelWindow(const UAbilitySystemComponent& AbilitySystemComponent, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, const FGameplayTagContainer& MissingOwnedTags) const;

    /*
     * 실행 중인 어빌리티가 붙였어야 하는데 지금 캐릭터 태그에 없는 태그를 모은다 (클라이언트).
     *
     * 발동 태그(ActivationOwnedTags)는 개수까지 서버에서 복제되고, 받은 값이 클라이언트의 값을 덮어쓴다.
     * 같은 태그를 붙이는 어빌리티를 연달아 쓰면(회피 -> 회피, 공격 -> 공격) 서버가 앞의 것을 끝낸 순간의 "0개"가
     * 이미 다음 것을 실행 중인 클라이언트에 도착해 태그가 잠깐 사라진다.
     * 그 사이에는 발동 차단 태그 검사가 통과돼 구간 밖에서 캔슬이 나가고, 서버는 그 발동을 거절한다.
     * 그래서 발동 검사에서는 실행 중인 어빌리티의 발동 태그를 캐릭터 태그에 있는 것으로 함께 본다.
     */
    void CollectMissingActivationOwnedTags(const UAbilitySystemComponent& AbilitySystemComponent, FGameplayTagContainer& OutMissingTags) const;

private:
    /* 이 입력 구간 중 하나라도 열려 있으면 CancelWindowBypassTags에 의한 발동 차단을 통과한다. 비워 두면 캔슬 구간을 쓰지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Cancel Window", meta = (Categories = "InputWindow"))
    FGameplayTagContainer ActivationCancelWindowTags;

    /* 캔슬 구간이 열려 있을 때 발동을 막지 않는 캐릭터 태그 (하위 태그 포함) */
    UPROPERTY(EditDefaultsOnly, Category = "Cancel Window")
    FGameplayTagContainer CancelWindowBypassTags;
#pragma endregion

#pragma region[Server Driven End]
    /*
     * 정상 종료를 서버가 스스로 정하는 어빌리티 (bServerDrivenEnd).
     *
     * 예측 어빌리티는 보통 조작 중인 클라이언트가 먼저 끝내고 서버에 종료를 알린다. 그런데 그 알림은 이동 패킷과
     * 다른 통로로 가서, 서버가 클라이언트와 다른 이동에서 어빌리티를 끝낼 수 있다 (끝난 직후 이동 하나만큼 위치 보정).
     * 서버의 원격 플레이어 몽타주는 클라이언트 이동 패킷으로 진행되므로, 서버가 자기 몽타주 끝에서 스스로 끝내면
     * 클라이언트와 같은 이동에서 끝난다.
     *
     *  - 켠 어빌리티는 정상 종료를 EndAbilityNormally()로 한다. 조작 중인 클라이언트는 서버에 알리지 않고 끝낸다.
     *  - 취소(CancelAbility)는 지금처럼 서로 알린다.
     *  - 클라이언트가 끝낸 직후 보낸 다음 발동 요청은 서버의 이 어빌리티가 아직 끝나기 전에 도착할 수 있다.
     *    ASC가 그 요청을 잠시 보관했다가 이 어빌리티가 끝나면 발동한다 (UROPAbilitySystemComponent, Pending Activation).
     */
public:
    FORCEINLINE bool IsServerDrivenEnd() const
    {
        return bServerDrivenEnd;
    }

    /* 이동 허용 구간(InputWindow.Allow.Move)에서 이동 입력으로 끝낸다. 조작 중인 머신과 서버가 각자 부른다
       (서버는 이동 패킷의 MoveCancel 플래그로. UROPAbilitySystemComponent::EndAbilitiesInMoveWindow) */
    virtual void EndByMoveInput();

    /* 가드 구간(InputWindow.Apply.Guard)에서 가드 키로 끝낼 수 있는 어빌리티인지 (공격, 회피, 착지, 페이블아츠).
       이어 갈 선입력을 기억해 둔 동안은 false를 돌려줘 선입력이 먼저 나가게 한다.
       피격 리액션은 자기 방식으로 끝내므로 여기에 해당하지 않는다 (UROPGA_HitReact::TryEndByGuardInput) */
    virtual bool CanEndByGuardInput() const { return false; }

    /* 가드 키로 끝낸다. 부르는 쪽은 EndByMoveInput과 같다 (UROPAbilitySystemComponent::EndAbilitiesInGuardWindow) */
    virtual void EndByGuardInput();

protected:
    void SetServerDrivenEnd(bool bEnable) { bServerDrivenEnd = bEnable; }

    /* 정상 종료. bServerDrivenEnd를 켠 어빌리티의 조작 중인 클라이언트는 서버에 알리지 않는다 */
    void EndAbilityNormally();

private:
    UPROPERTY(EditDefaultsOnly, Category = "Network")
    bool bServerDrivenEnd = false;
#pragma endregion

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

#pragma region[Server Event]
    /*
     * 위 Client Event의 반대 방향 : 어빌리티 실행 중 서버가 조작 중인 클라이언트의 같은 어빌리티에 무언가를 알려야 할 때 쓰는 범용 통로.
     * 서버만 아는 결과로 진행이 갈릴 때 쓴다 (예: 타격이 맞았는지에 따라 다음 동작이 달라지는 경우).
     *
     *  서버       : SendServerEventToClient(EventTag, Payload)
     *  클라이언트 : OnServerEventReceived에 연결한 뒤 FlushPendingServerEvents() 호출
     *
     * 같은 발동끼리 짝짓는 열쇠는 발동 예측 키다. 클라이언트가 예측으로 발동한 어빌리티(LocalPredicted)에서만 쓴다.
     * 받는 쪽은 조작 중인 클라이언트 하나뿐이다 (다른 클라이언트에는 가지 않는다).
     * Reliable RPC라 순서대로 도착하지만, 그 사이 클라이언트 어빌리티가 먼저 끝났으면 전달되지 않고 버려진다.
     */
public:
    /* 조작 중인 클라이언트 : 서버 이벤트 수신 델리게이트. 어빌리티 종료 시 자동으로 비워진다 */
    FROPOnAbilityServerEventReceived OnServerEventReceived;

    /* 수신 델리게이트에 연결된 것이 있는지 여부 (ASC가 바로 전달할지 보관할지 판단하는 데 쓴다) */
    bool IsServerEventBound() const;

    /* ASC가 클라이언트에서 받은 서버 이벤트를 전달할 때 호출한다 */
    void ReceiveServerEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    /* 아래 두 함수는 어빌리티 자신과 그 어빌리티의 AbilityTask가 쓴다 */
public:
    /**
     * 서버에서 조작 중인 클라이언트의 같은 어빌리티로 이벤트를 보낸다.
     * 서버가 아니거나, 서버가 직접 조종하는 캐릭터(리슨 서버 호스트, AI)면 아무것도 보내지 않고 false를 반환한다.
     * (그 경우 받을 클라이언트가 없다. 호출하는 쪽이 같은 머신에서 바로 처리하면 된다)
     */
    bool SendServerEventToClient(const FGameplayTag& EventTag, const FInstancedStruct& Payload = FInstancedStruct());

    /**
     * 조작 중인 클라이언트 : 수신 델리게이트를 연결하기 전에 먼저 도착해 보관된 이벤트를 받은 순서대로 전달한다.
     * OnServerEventReceived에 연결한 직후 호출한다.
     */
    void FlushPendingServerEvents();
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
     * 액션 그룹이 아닌 동작 데이터를 쓰는 어빌리티(리전암)는 자식에서 바꾼다.
     */
    virtual UAnimMontage* FindActionMontage(const FName& ActionName) const;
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
