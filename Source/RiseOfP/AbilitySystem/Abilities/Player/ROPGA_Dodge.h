// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include <ActiveGameplayEffectHandle.h>
#include <GameplayTagContainer.h>
#include <GameplayPrediction.h>
#include <Engine/TimerHandle.h>
#include "ROPGA_Dodge.generated.h"

class UAbilityTask_PlayMontageAndWait;
class UROPAbilityTask_TrackInputWindow;
class UROPDefenseWindowComponent;
class UGameplayEffect;
class UAnimMontage;

/**
 * 회피(대시) Ability
 *
 * 질주와 같은 키를 짧게 눌렀다 떼면 발동한다 (입력 액션은 따로, Tap 트리거 → Triggered).
 * 조작 중인 클라이언트가 먼저 실행하고 서버가 확인한다 (LocalPredicted).
 *
 * 방향
 *  - 발동하는 순간 조작 중인 클라이언트가 방향(EROPDodgeDirection)과 입력 방향(Yaw)을 정해
 *    발동 요청의 이벤트 데이터에 실어 보낸다 (FillActivationEventData → TriggerEventData->TargetData,
 *    FROPGameplayAbilityTargetData_Dodge).
 *    서버와 클라이언트가 같은 값으로 같은 몽타주를 재생한다.
 *  - 타겟잠금 아님 : 입력 방향으로 돌아서 앞 대시. 입력이 없으면 뒤 대시.
 *  - 타겟잠금 중   : 대상 기준 앞 / 뒤 / 왼쪽 / 오른쪽 대시. 입력이 없으면 뒤 대시.
 *
 * 몽타주는 아바타의 액션 그룹 컴포넌트에서 동작 이름으로 찾는다 (무기와 무관한 공용 몽타주 → CommonMontages).
 *
 * 실행 중에는 State.UseAbility.Dodge가 붙는다. 이동 컴포넌트가 State.UseAbility를 보고 가드 / 질주 상태를 끈다.
 *
 * 무적 (서버)
 *  - 몽타주의 "Defense Window (ROP)" 노티파이 구간 동안 무적 GE(InvulnerableEffectClass)를 적용하고,
 *    방어 구간 기록(UROPDefenseWindowComponent)에 남긴다. 구간이 닫히거나 어빌리티가 끝나면 걷는다.
 *
 * 스태미나 (StaminaCostEffectClass를 지정했을 때)
 *  - 확인 : 스태미나가 0보다 커야 발동한다. 소모량보다 적어도 발동하고 스태미나는 0에서 멈춘다 (원작 _require_stamina_point = 1).
 *  - 소모 : 발동할 때 서버에서 StaminaCost만큼 (원작 대시 18, 연속 대시 24).
 *
 * 입력 구간
 *  - 입력 구간 태스크(UROPAbilityTask_TrackInputWindow)가 회피 몽타주의 입력 구간을 기억한다.
 *  - 회피 → 공격 : 콤보 어빌리티가 공격 구간에서 이 어빌리티를 끊고 발동한다 (UROPGA_ComboAttackBase).
 *  - 회피 → 다시 회피 / 구르기 : 이 어빌리티가 입력을 받아 몽타주만 바꿔 이어 간다 (Chain 구역).
 *  - 공격 → 회피 : 공격 몽타주의 회피 구간이 열려 있으면 공격을 끊고 발동한다 (캔슬 구간, UROPGameplayAbility).
 */
UCLASS()
class RISEOFP_API UROPGA_Dodge : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_Dodge();

public:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle,
                                const FGameplayAbilityActorInfo* ActorInfo,
                                const FGameplayAbilityActivationInfo ActivationInfo,
                                const FGameplayEventData* TriggerEventData) override;

    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle,
                            const FGameplayAbilityActorInfo* ActorInfo,
                            const FGameplayAbilityActivationInfo ActivationInfo,
                            bool bReplicateEndAbility,
                            bool bWasCancelled) override;

    /* 발동 조건 : 스태미나를 쓰는 회피(StaminaCostEffectClass 지정)는 스태미나가 0보다 커야 한다 */
    virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle,
                           const FGameplayAbilityActorInfo* ActorInfo,
                           OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

    /* 기억해 둔 회피 입력을 버린다 (회피 중에 다른 입력이 예약됐을 때 ASC가 부른다) */
    virtual void ClearReservedInput() override;

    /* 회피 중에 들어온 입력 (다시 회피 / 구르기) */
    virtual void OnNotifyAbilityInput(const FInputActionValue& InputActionValue, const FGameplayTag& InputTag, ETriggerEvent InputTrigger) override;

    /* 발동 요청에 회피 방향을 싣는다 (조작 중인 머신, CDO에서 불린다) */
    virtual void FillActivationEventData(const FGameplayAbilityActorInfo* ActorInfo, FGameplayEventData& EventData) const override;

    /* 회피 몽타주에서 그 입력 구간이 지금 열려 있는지 여부 */
    virtual bool IsInputWindowOpen(const FGameplayTag& WindowTag) const override;

    /* 가드 구간에서 가드 키로 끊을 수 있다. 다음 회피를 미리 눌러 두었으면 그 회피가 먼저다 */
    virtual bool CanEndByGuardInput() const override { return !bChainReserved; }

#pragma region[Direction]
private:
    /* 지금 상태(타겟잠금, 이동 입력)로 회피 방향을 정한다. OutYaw : 입력 방향 (월드 Yaw, FreeForward에서만 쓴다) */
    EROPDodgeDirection ResolveDirection(const FGameplayAbilityActorInfo* ActorInfo, float& OutYaw) const;

    /* 발동 요청의 이벤트 데이터에서 회피 방향과 Yaw를 꺼낸다.
       회피 요청 데이터가 없거나 범위를 벗어난 값이면 false (클라이언트가 보낸 값이므로 확인한다) */
    static bool ReadRequest(const FGameplayEventData& EventData, EROPDodgeDirection& OutDirection, float& OutYaw);

    /* 구르기 방향을 정한다 (입력 방향으로 돌아서 앞 구르기, 입력이 없으면 뒤 구르기). OutYaw : 입력 방향 */
    EROPDodgeDirection ResolveRollDirection(const FGameplayAbilityActorInfo* ActorInfo, float& OutYaw) const;

    /* 연속 회피(구르기) 방향인지 */
    static bool IsRollDirection(EROPDodgeDirection Direction);

    /* 방향에 해당하는 동작 이름 (DirectionActions). 지정되지 않은 방향이면 NAME_None */
    FName GetActionName(EROPDodgeDirection Direction) const;
#pragma endregion

#pragma region[Montage]
private:
    /**
     * 그 방향의 회피 몽타주를 재생한다 (처음 시작, 이어 가기 공용).
     * 이전 몽타주의 대기 / 방어 구간 / 회복 정지를 정리하고, 입력 구간 추적 대상을 새 몽타주로 바꾸고,
     * 서버에서는 스태미나를 소모한다. 몽타주가 없으면 false.
     */
    bool StartDodge(EROPDodgeDirection Direction, float DodgeYaw);

    /* 뒤로 회피하는 동안의 표시 태그(State.Dodge.Back)를 붙이거나 뗀다 */
    void SetBackDodgeTag(bool bEnable);

    UFUNCTION()
    void OnDodgeMontageFinished();

    UFUNCTION()
    void OnDodgeMontageCancelled();
#pragma endregion

#pragma region[Chain]
    /*
     * 회피 중 다시 회피 / 구르기 (같은 어빌리티가 몽타주만 바꿔 이어 간다. 콤보 넘김과 같은 방식).
     *
     *  - 구르기 구간(InputWindow.Apply.DoubleDodge, 대시 초반의 짧은 구간)에서 회피 입력 → 구르기
     *  - 회피 구간(InputWindow.Apply.Dodge, 끝자락)에서 회피 입력 → 보통 회피를 새로 시작
     *  - 예약 구간(InputWindow.Reserve)에서 회피 입력 → 기억해 두었다가 회피 구간이 열리는 순간 보통 회피
     *  - 그 밖의 입력은 무시한다
     *
     * 머신별 흐름
     *  - 조작 중인 클라이언트   : 입력 → 방향 결정 → 서버로 요청 전송 → 바로 이어 간다 (예측)
     *  - 서버 (원격 플레이어)   : 요청 수신 → 횟수 / 스태미나 / 구간 확인 → 이어 간다. 틀리면 어빌리티를 취소한다
     *  - 서버가 조종하는 캐릭터 : 전송 없이 바로 이어 간다
     *
     * 서버에서 구간이 아직 안 열렸으면 바로 거부하지 않고 ChainWindowWaitTime 동안 요청을 보관한다.
     * (클라이언트는 구간이 열리는 순간에 보낼 수 있고, 그 요청이 서버의 구간 시작보다 조금 먼저 도착할 수 있다)
     */
private:
    /* 회피 중에 회피 입력이 들어왔다 (조종하는 머신).
       구르기 구간이면 바로 구르기, 회피 구간이면 바로 보통 회피, 예약 구간이면 기억해 둔다, 그 외에는 무시한다 */
    void HandleDodgeInputPressed();

    /* 이어 가기 요청 : 방향을 정해 서버에 알리고 바로 이어 간다 (조종하는 머신) */
    void RequestChain(bool bRoll);

    /* 이어 가기 : 횟수를 올리고 그 방향의 회피를 시작한다 */
    void ChainTo(EROPDodgeDirection Direction, float DodgeYaw);

    /* 서버 : 조작 중인 클라이언트가 보낸 이벤트 수신 (Event.Ability.Dodge.Chain) */
    void HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

    /* 입력 구간이 열림 → 서버에서 그 구간을 기다리던 요청이 있으면 이어 간다 */
    void HandleInputWindowOpened(const FGameplayTag& WindowTag);

    /* 제한 시간 안에 구간이 열리지 않음 → 거부 */
    void OnPendingChainTimeout();

    /* 보관 중인 요청과 타이머 정리 */
    void ClearPendingChainRequest();

    /* 이어 가기 요청 거부 (로그 + 어빌리티 취소) */
    void RejectChain(const TCHAR* Reason);

    /* 그 방향으로 이어 가려면 열려 있어야 하는 입력 구간 */
    static FGameplayTag GetChainWindowTag(EROPDodgeDirection Direction);

private:
    /* 구간이 열리기를 기다리며 보관 중인 이어 가기 요청 (서버) */
    struct FPendingChainRequest
    {
        EROPDodgeDirection Direction = EROPDodgeDirection::FreeBack;
        float Yaw = 0.f;

        /* 요청과 함께 온 예측 키. 나중에 이어 갈 때 이 키로 예측 구간을 다시 연다 */
        FPredictionKey PredictionKey;
    };

    TOptional<FPendingChainRequest> PendingChainRequest;

    FTimerHandle PendingChainTimer;

    /* 예약 구간에서 누른 회피 입력이 있는지 (조종하는 머신). 회피 구간이 열리면 쓴다 */
    bool bChainReserved = false;

    /* 이 발동에서 이어 간 횟수 (클라이언트와 서버가 같은 단계인지 확인하는 데 쓴다) */
    int32 ChainCount = 0;

    /* 서버가 구간이 열리기를 기다려 주는 최대 시간 (초) */
    float ChainWindowWaitTime = 0.2f;
#pragma endregion

#pragma region[Defense Window]
private:
    /* 방어 구간 노티파이 이벤트 (서버, Event.DefenseWindow.Open / Close) */
    void OnDefenseWindowEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

    /* 방어 구간 이벤트 수신 연결 / 해제 (서버) */
    void BindDefenseWindowEvent();
    void UnbindDefenseWindowEvent();

    /* 이 발동에서 연 방어 구간을 모두 닫고 무적 GE를 걷는다 (서버) */
    void CloseAllDefenseWindows();

    /* 아바타의 방어 구간 기록 컴포넌트 */
    UROPDefenseWindowComponent* GetDefenseWindowComponent() const;
#pragma endregion

#pragma region[Stamina]
private:
    /* 스태미나가 남아 있는지 (스태미나 Attribute가 없거나 StaminaCostEffectClass가 비어 있으면 true) */
    bool HasStaminaForDodge(const UAbilitySystemComponent* ASC) const;

    /* 스태미나 소모 (서버) */
    void ApplyStaminaCost(float Cost);
#pragma endregion

private:
    /* 회피 몽타주의 대기 태스크 */
    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_PlayMontageAndWait> DodgeMontageTask;

    /* 회피 몽타주의 입력 구간 추적 태스크 */
    UPROPERTY(Transient)
    TObjectPtr<UROPAbilityTask_TrackInputWindow> InputWindowTask;

    /* 지금 재생 중인 회피 몽타주 (방어 구간 이벤트가 이 몽타주가 보낸 것인지 확인) */
    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> DodgeMontage;

    /* 이 발동에서 열어 둔 방어 구간들 (서버). 닫히면 뺀다 */
    TArray<FGameplayTag> OpenDefenseWindows;

    /* 지금 적용 중인 무적 GE (서버) */
    FActiveGameplayEffectHandle InvulnerableEffectHandle;

    FDelegateHandle DefenseWindowEventHandle;

    /* 이 발동에서 State.Dodge.Back을 붙였는지 (끝날 때 뗀다) */
    bool bBackDodgeTagAdded = false;

protected:
    /* 방향별 동작 이름 (액션 그룹 ActionMontages 또는 캐릭터 CommonMontages의 키). 기본값은 생성자에서 채운다 */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge")
    TMap<EROPDodgeDirection, FName> DirectionActions;

    /* 몽타주 재생 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0.1"))
    float DodgeMontagePlayRate = 1.f;

    /* 이 크기(cm/s²)보다 큰 이동 가속도가 있어야 이동 입력이 있는 것으로 본다 */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge", meta = (ClampMin = "0.0"))
    float MinInputAcceleration = 10.f;

    /* 몽타주의 방어 구간(무적) 동안 적용할 GE (무한 지속, State.Invulnerable.Dodge 부여) */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge|Defense")
    TSubclassOf<UGameplayEffect> InvulnerableEffectClass;

    /* 스태미나 소모 GE (Instant, Stamina Add, SetByCaller Data.Stat.Player.Stamina = -소모량).
       비워 두면 스태미나를 확인하지도 소모하지도 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge|Stamina")
    TSubclassOf<UGameplayEffect> StaminaCostEffectClass;

    /* 스태미나 소모량 (원작 SkillInfo _consume_stamina_point : 대시 18, 연속 대시 24) */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge|Stamina", meta = (ClampMin = "0.0"))
    float StaminaCost = 18.f;

    /* 연속 회피(구르기)의 스태미나 소모량 */
    UPROPERTY(EditDefaultsOnly, Category = "Dodge|Stamina", meta = (ClampMin = "0.0"))
    float RollStaminaCost = 24.f;
};
