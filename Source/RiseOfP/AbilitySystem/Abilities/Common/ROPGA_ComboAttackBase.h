// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/ROPGameplayAbility.h>
#include <AbilitySystem/Defines/ROPAbilityStructs.h>
#include "ROPGA_ComboAttackBase.generated.h"

class UROPAbilityTask_AdvanceCombo;
class UROPAbilityTask_TrackInputWindow;
class UAbilityTask_PlayMontageAndWait;
class UROPAbilityTask_HitTrace;
class UGameplayEffect;
struct FROPComboData;
struct FROPComboFallAttack;
class UROPActionGroupComponent;
class UROPActionSetData;
struct FROPComboLink;
struct FROPHitResult;
struct FROPSkillHitRow;

/**
 * 콤보 공격 Ability 베이스 (플레이어 / 몬스터 공용)
 *
 * 아바타의 현재 액션 그룹(UROPActionGroupData)에서 콤보 연결(ComboTables[ComboTableTag])과 몽타주(Actions)를 읽는다.
 *  1. ResolveStartAction()으로 시작 동작을 정하고 그 몽타주를 재생한다 (기본 : 시작 입력 태그 + 캐릭터 태그, 몬스터 : 이벤트로 받은 동작 이름).
 *     다음 동작으로 넘어갈 때는 연결의 StartSection부터 재생한다.
 *  2. 넘김 태스크(UROPAbilityTask_AdvanceCombo)가 다음 동작을 알려 주면 그 몽타주로 넘어간다.
 *  3. 몽타주가 끝까지 재생되거나 끊기면 Ability 종료.
 *
 * "언제, 어느 연결로 넘길지"는 자식 클래스가 정한다. 판단이 끝나면 TryAdvance(연결)를 부른다.
 *  - 플레이어 : 입력과 몽타주의 입력 구간으로 판단 (UROPGA_PlayerComboAttack)
 *               입력 구간은 몽타주의 "Input Window (ROP)" 노티파이가 알리고, 넘김 태스크가 열린 구간을 기억한다.
 *  - 몬스터   : 구간이 열릴 때 대상과의 거리·각도 조건(FROPComboLink::Condition)으로 판단 (UROPGA_MonsterComboAttack)
 *
 * 실행 중에는 State.UseAbility.Attack이 붙는다. 이동 컴포넌트가 이 태그를 보고 가드 / 질주 상태를 끈다.
 * 
 * 공격 판정 (서버) : 히트 태스크(UROPAbilityTask_HitTrace)가 몽타주의 "Hit Check (ROP)" 노티파이 구간을 판정하고,
 *                  맞으면 ApplyHitDamage로 데미지 GE(HitDamageEffectClass)를 대상에 적용한다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPGA_ComboAttackBase : public UROPGameplayAbility
{
    GENERATED_BODY()

public:
    UROPGA_ComboAttackBase();

    /* 이 ASC에서 지금 실행 중인 콤보 어빌리티 중 그 콤보 표(Combo.*)를 쓰는 것의 현재 동작 이름. 없으면 NAME_None (UI 등 어빌리티 밖에서 조회용) */
    static FName FindCurrentActionName(const UAbilitySystemComponent* ASC, const FGameplayTag& TableTag);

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

    /* 발동 직전의 캐릭터 태그를 기억해 둔다 (회피를 끊고 시작할 때, 끊기 전의 회피 상태로 시작 동작을 고른다) */
    virtual void PreActivate(const FGameplayAbilitySpecHandle Handle,
                             const FGameplayAbilityActorInfo* ActorInfo,
                             const FGameplayAbilityActivationInfo ActivationInfo,
                             FOnGameplayAbilityEnded::FDelegate* OnGameplayAbilityEndedDelegate,
                             const FGameplayEventData* TriggerEventData = nullptr) override;

    /* 회피 중에 온 공격 요청은 그 입력의 적용 구간이 열려 있을 때만 받는다 (약공격 -> 약공격 구간, 강공격 -> 강공격 구간) */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;

    /* 발동 조건 : 스태미나를 쓰는 콤보(StaminaCostEffectClass 지정)는 스태미나가 0보다 커야 시작할 수 있다 */
    virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle,
                           const FGameplayAbilityActorInfo* ActorInfo,
                           OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

protected:
    /* 어떤 입력으로 콤보를 시작했는지. 서버와 조작 중인 클라이언트에서 같은 값이 나와야 한다 (기본 ResolveStartAction이 쓴다) */
    virtual FGameplayTag GetStartInputTag(const FGameplayEventData* TriggerEventData) const { return FGameplayTag(); }

    /* 시작 동작 이름. 기본 : 콤보 표의 Starts에서 시작 입력 태그와 캐릭터 태그로 찾는다. 없으면 NAME_None (발동 취소) */
    virtual FName ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const;

    /* 시작 동작 몽타주를 재생할 섹션. 기본 : NAME_None (처음부터). 낙하 공격이 이미 착지했으면 착지 섹션을 쓰고 이 값은 쓰지 않는다 */
    virtual FName ResolveStartSection(const FGameplayEventData* TriggerEventData, const FName& StartAction) const { return NAME_None; }

    /* 다음 동작으로 넘어간 직후 호출된다 (새 몽타주 재생을 시작한 뒤) */
    virtual void OnComboAdvanced(const FName& NewAction) {}

    /* 현재 동작의 몽타주에서 입력 구간이 열렸을 때 호출된다 (열린 구간 태그) */
    virtual void OnInputWindowOpened(const FGameplayTag& WindowTag) {}

    /* 현재 동작의 몽타주에서 입력 구간이 닫혔을 때 호출된다 (닫힌 구간 태그).
       다음 동작으로 넘어가 구간 목록이 비워지는 경우에는 호출되지 않는다 (그때는 OnComboAdvanced) */
    virtual void OnInputWindowClosed(const FGameplayTag& WindowTag) {}

    /* 낙하 공격이 착지해서 착지 섹션으로 넘어간 직후 호출된다 (조작 중인 머신과 서버 각자) */
    virtual void OnFallAttackLanded() {}

    /* 현재 동작의 몽타주에서 그 입력 구간이 지금 열려 있는지 여부 */
    virtual bool IsInputWindowOpen(const FGameplayTag& WindowTag) const override;

    /* 넘김 요청. Link는 GetCurrentLinks에서 고른 현재 동작의 연결. 넘어갔으면 true */
    bool TryAdvance(const FROPComboLink& Link);

    /* 현재 동작의 연결 목록. 없으면 nullptr */
    const TArray<FROPComboLink>* GetCurrentLinks() const;

    /* 넘김 태스크 (Ability 실행 중에만 유효) */
    FORCEINLINE UROPAbilityTask_AdvanceCombo* GetAdvanceComboTask() const { return AdvanceComboTask; }

    /* 지금 재생 중인 동작 이름. 실행 중이 아니면 NAME_None */
    FName GetCurrentActionName() const;

    /* 이 캐릭터에서 지금 실행 중인 다른 콤보 어빌리티의 현재 동작 이름. 없으면 NAME_None.
       발동하며 그 어빌리티를 끊기 전에 불러야 한다 (직전 동작으로 시작 동작을 고르는 표에 쓴다) */
    FName FindRunningComboAction(const FGameplayAbilityActorInfo* ActorInfo) const;

    /* 발동 직전에 실행 중이던 다른 콤보 어빌리티의 동작 이름 (PreActivate에서 기억). 없으면 NAME_None */
    FORCEINLINE const FName& GetActivationPreviousAction() const { return ActivationPreviousAction; }

    /* 이 어빌리티가 읽을 동작 데이터 (콤보 표와 몽타주). 기본 = 아바타의 현재 액션 그룹, 리전암 = 장착한 리전암 아이템의 동작 데이터.
       발동 전(CDO)에도 불리므로 넘겨받은 ActorInfo만 쓴다. 자식이 바꾸면 FindActionMontage도 같이 바꿀 것 */
    virtual const UROPActionSetData* FindActionSet(const FGameplayAbilityActorInfo* ActorInfo) const;

    /* 그 동작 데이터에서 ComboTableTag의 콤보 표. 없으면 nullptr (발동 전에도 쓸 수 있다) */
    const FROPComboData* FindComboData(const FGameplayAbilityActorInfo* ActorInfo) const;

    /* 발동한 인스턴스의 콤보 표. 없으면 nullptr (콤보 넘김 태스크에도 연결해 준다) */
    const FROPComboData* GetComboData() const;

    /* 공격이 대상에 맞았을 때 데미지 적용 (서버, 히트 태스크의 OnHit에서 호출)
        = MakeHitDamageSpec(판정) + ApplyHitDamageSpec(확정). 방어 유예(9-3)에서는 둘을 나눠 부름 */
    virtual void ApplyHitDamage(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    /* 판정 : 맞은 순간 데미지 스펙을 만든다 (서버) -> 계산 값과 데미지 타입 태그가 이때 고정됨
       데미지 GE 미지정/대상 ASC 없음/데미지 0 이하면 무효 핸들
       임시 계산 : 공격력 x 히트 데이터 물리 배율 x 부위 데미지 배율 -> SetByCaller Data.Damage
       데미지 타입 태그(히트 데이터의 물리 / 속성 타입)를 GE의 동적 에셋 태그로 붙임 (사망 이벤트의 InstigatorTags로 전달됨) */
    virtual FGameplayEffectSpecHandle MakeHitDamageSpec(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const;

    /*
     * 스태미나 (StaminaCostEffectClass를 지정한 콤보만. 몬스터처럼 비워 두면 확인도 소모도 하지 않는다)
     *  - 확인 : 동작을 시작할 때 스태미나가 0보다 커야 한다 (첫 발동 = CheckCost, 다음 동작 = 넘김 태스크의 CanAdvance).
     *           소모량보다 적어도 0보다 크면 공격할 수 있고, 스태미나는 0에서 멈춘다 (원작 _require_stamina_point = 1).
     *  - 소모 : 타격 판정 구간이 열릴 때 서버에서 (맞았는지와 상관없음). 한 동작에서 같은 타격 번호는 한 번만 소모한다
     *           (한 타격에 판정 구간이 여러 개일 수 있다).
     *  - 회복 정지 : 몽타주의 "Stamina Regen Block (ROP)" 구간 동안 서버에서 회복 정지 GE를 적용한다. 이 처리는 베이스(UROPGameplayAbility)에 있다.
     */

    /* 스태미나가 남아 있는지 (스태미나 Attribute가 없거나 StaminaCostEffectClass가 비어 있으면 true) */
    bool HasStaminaForAction(const UAbilitySystemComponent* ASC) const;

    /* 이 연결로 다음 동작에 넘어갈 수 있는지 (넘김 태스크가 조작 중인 클라이언트와 서버에서 각각 묻는다).
       기본 : 스태미나가 남아 있어야 한다. 자식이 조건을 더한다 (페이블아츠 : 다음 동작의 필요 칸) */
    virtual bool CanAdvanceToLink(const FROPComboLink& Link) const;

    /*
     * 서버가 정하는 몽타주 끝 연결 (서버만 아는 조건으로 갈리는 동작. 예: 표식이 남아 있으면 마무리, 없으면 실패 동작)
     *
     * 평소 몽타주 끝 연결은 조작 중인 클라이언트와 서버가 통신 없이 각자 넘어간다 (TryPlayFollowUp).
     * 현재 동작의 몽타주 끝 연결 중 IsServerDecidedLink가 참인 것이 하나라도 있으면 그 동작은 아래처럼 돈다.
     *  - 서버       : 연결을 위에서부터 보고 첫 통과 연결로 확정한다 (서버 조건 연결은 CheckServerLinkCondition까지 통과해야 한다).
     *                 확정은 한 번뿐이고 되돌리지 않는다. 확정하는 즉시 클라이언트에 알린다 (Event.Ability.Combo.FollowUp).
     *                 조건이 이미 충족됐으면 몽타주 끝을 기다리지 않고 미리 확정한다 (동작 시작 때, 자식이 TryCommitFollowUp(false)를 부를 때)
     *                 -> 클라이언트가 자기 몽타주 끝 전에 결과를 받는다.
     *  - 클라이언트 : 자기 몽타주 끝에서 통보가 와 있으면 그 동작으로, 아직이면 서버 조건이 없는 첫 연결(실패 쪽)로 먼저 넘어간다.
     *                 뒤늦게 온 통보가 다르면 그 동작으로 바꿔 재생한다 (원작이 실패 몽타주 초반에 한 번 더 확인하는 것과 같은 모양).
     */
    /* 이 연결의 조건을 서버만 판단할 수 있는지. 기본 false */
    virtual bool IsServerDecidedLink(const FROPComboLink& Link) const { return false; }

    /* 서버 : 서버 조건 연결의 조건이 지금 충족됐는지. 기본 true */
    virtual bool CheckServerLinkCondition(const FROPComboLink& Link) const { return true; }

    /* 조작 중인 클라이언트 : 현재 동작에 대해 서버가 알려 온 몽타주 끝 연결. 아직 오지 않았으면 nullptr */
    const FROPComboLink* GetReceivedFollowUpLink() const;

    /* 조작 중인 클라이언트 : 현재 동작에 대한 서버의 결정을 받은 직후 호출된다 */
    virtual void OnFollowUpReceived() {}

    /* 서버 : 몽타주 끝 연결을 확정해 본다 (이미 확정했으면 아무것도 하지 않는다).
       bFinal = false : 조건이 이미 충족된 경우만 확정 (아직 모르면 그대로 둔다) / true : 몽타주 끝. 통과하는 첫 연결로 반드시 정한다 */
    void TryCommitFollowUp(bool bFinal);

    /* 현재 동작의 입력 구간을 노티파이 없이 연다. 서버에서 열리기를 기다리던 넘김 요청이 있으면 바로 넘어간다 */
    void OpenInputWindow(const FGameplayTag& WindowTag);

    /* 현재 동작에 몽타주 끝 연결(콤보 표, ApplyWindowTag = InputWindow.Apply.MontageEnd)이 있으면 그 동작으로 넘어간다. 넘어갔으면 true */
    bool TryPlayFollowUp();

    /* 이 타격의 스태미나 소모량 (양수) = (SkillHitRow의 고정값 + 무기 기준 소모량 x SkillHitRow의 배율) x (1 - 공격 스태미나 감소율) */
    virtual float ResolveStaminaCost(int32 HitIndex, const FROPSkillHitRow* SkillHitRow) const;

    /* 이 공격의 물리 공격력. 기본 = 캐릭터의 AttackPower Attribute, 리전암 = 리전암 아이템의 공격력 */
    virtual float GetHitAttackPower() const;

    /* 타격 판정 구간이 열렸을 때 (서버, 맞았는지와 상관없음). 한 동작에서 같은 타격 번호는 한 번만 불린다.
       자식이 타격마다 할 일을 넣는다 (리전암 : 게이지 소모) */
    virtual void OnHitWindowOpened(int32 HitIndex, const FROPSkillHitRow* SkillHitRow) {}

    /* ApplyHitDamage에서 대상에게 데미지를 적용한 직후 (서버). 자식이 타격 결과로 할 일을 넣는다 (플레이어 : 페이블 충전) */
    virtual void OnHitDamageApplied(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) {}

    /* 투사체가 노릴 대상 (서버). 없으면 투사체가 가장 가까운 상대를 고른다 */
    virtual AActor* GetProjectileTarget() const { return nullptr; }

public:
    /* 확정 : 만든 데미지 스펙을 대상에 적용 (서버)
       보류 후 확정 때 공격자 어빌리티가 끝났을 수 있어 대상 ASC에 직접 적용 (가해자 정보는 스펙의 Context에 있음) */
    static void ApplyHitDamageSpec(const FGameplayEffectSpecHandle& SpecHandle, AActor* Target);

private:
    /* 지금 액션 그룹에 낙하 공격(콤보 표의 FallAttack)이 지정돼 있고 그 몽타주가 있는지. 발동 전(CDO)에도 불리므로 ActorInfo만 쓴다 */
    bool HasFallAttack(const FGameplayAbilityActorInfo* ActorInfo) const;

    /* 캐릭터 태그에 맞고 몽타주도 있는 낙하 공격 줄. 없으면 nullptr */
    const FROPComboFallAttack* FindFallAttack(const UROPActionGroupComponent* ActionGroupComponent, const FROPComboData& Table, const FGameplayTagContainer& OwnerTags) const;

    /*
     * 낙하 공격의 착지 처리.
     * 낙하 루프 섹션이 반복되는 동안 착지를 기다렸다가(WaitFallAttackLanding) 착지 섹션으로 넘긴다(StartFallAttackLanding).
     * 조작 중인 클라이언트와 서버가 각자 자기 착지 이벤트에 넘긴다 (같은 이동에서 넘어간다).
     */
    void WaitFallAttackLanding();
    void StartFallAttackLanding();
    void CheckFallAttackLanded();
    bool IsAvatarFalling() const;

    /* 내려찍기 동안 걷지 못하게 한다 (State.Movement.Immobile). 착지 섹션으로 넘어갈 때 붙이고, 다음 동작으로 넘어가거나 끝날 때 뗀다 */
    void SetFallAttackImmobile(bool bImmobile);

    UFUNCTION()
    void OnFallAttackLandedEvent(FGameplayEventData Payload);

    /* 동작 몽타주 재생 (StartSection부터, NAME_None이면 처음부터). 이전 몽타주의 대기를 끝내고 새 몽타주로 넘어간다. 몽타주가 없으면 false */
    bool PlayComboMontage(const FName& ActionName, const FName& StartSection = NAME_None);

    /* 넘김 태스크 콜백 */
    void HandleComboAdvanced(const FName& NextAction);
    void HandleComboRejected();
    void HandleInputWindowOpened(const FGameplayTag& WindowTag);

    /* 입력 구간 추적 태스크 콜백 */
    void HandleInputWindowClosed(const FGameplayTag& WindowTag);

    /* 히트 태스크 콜백 (서버) */
    void HandleHitTrace(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    /* 히트 태스크 콜백 (서버) : 판정 구간이 열림 -> 스태미나 소모, OnHitWindowOpened */
    void HandleHitWindowOpened(int32 HitIndex, const FROPSkillHitRow* SkillHitRow);

    /* 이 타격의 스태미나 소모 (StaminaCostEffectClass를 지정한 콤보만) */
    void ConsumeHitStamina(int32 HitIndex, const FROPSkillHitRow* SkillHitRow);

    /* 넘김 태스크의 조건 확인 콜백 */
    bool HandleCanAdvance(const FROPComboLink& Link);

    /* 투사체 발사 노티파이 (서버) : 투사체를 생성한다 */
    UFUNCTION()
    void OnFireProjectileEvent(FGameplayEventData Payload);

private:
    /* 몽타주 종료 콜백 */
    UFUNCTION()
    void OnComboMontageFinished();

    UFUNCTION()
    void OnComboMontageCancelled();

    /* 몽타주 블렌드 아웃 시작 (끝까지 재생됐을 때만) : 몽타주 끝 연결이 있으면 여기서 넘어간다 */
    UFUNCTION()
    void OnComboMontageBlendOut();

    /* 결정 시점 구간(InputWindow.Apply.FollowUpCheck)이 열렸다 : 조건이 충족돼 있지 않으면 몽타주 끝을 기다리지 않고 바로 넘어간다.
       이 구간을 놓지 않은 몽타주는 몽타주 끝에서 갈린다 */
    void HandleFollowUpCheck();

    /* 현재 동작의 몽타주 끝 연결을 서버가 정하는지 (서버 조건 연결이 하나라도 있는지) */
    bool HasServerDecidedFollowUp() const;

    /* 현재 동작의 몽타주 끝 연결 중 그 동작으로 가는 것 (켜져 있는 것). 없으면 nullptr */
    const FROPComboLink* FindFollowUpLinkTo(const FName& NextAction) const;

    /* 조작 중인 클라이언트 : 서버 이벤트 수신 (몽타주 끝 연결 통보) */
    void HandleServerEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);

private:
    /* 서버 : 현재 동작에서 확정한 몽타주 끝 연결의 다음 동작 (아직이면 None). 동작이 바뀌면 비운다 */
    FName CommittedFollowUpAction;

    /* 조작 중인 클라이언트 : 현재 동작에 대해 받은 서버의 결정 (bHasReceivedFollowUp일 때만 유효). 동작이 바뀌면 비운다 */
    FROPComboFollowUpPayload ReceivedFollowUp;
    bool bHasReceivedFollowUp = false;

    /* 조작 중인 클라이언트 : 통보 없이 먼저 이어 간 기록 (어느 동작·몇 번째 넘김에서 넘어왔는지).
       뒤늦게 온 통보가 이 기록과 맞고 다음 동작이 다르면 바로잡는다 */
    bool bFollowUpPredicted = false;
    FName PredictedFromAction;
    int32 PredictedFromCount = 0;

private:
    UPROPERTY(Transient)
    TObjectPtr<UROPAbilityTask_AdvanceCombo> AdvanceComboTask;

    /* 콤보 몽타주의 입력 구간 추적 태스크 (지금 어떤 구간이 열려 있는지 기억한다) */
    UPROPERTY(Transient)
    TObjectPtr<UROPAbilityTask_TrackInputWindow> InputWindowTask;

    /* 현재 동작 몽타주의 대기 태스크 */
    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_PlayMontageAndWait> ComboMontageTask;

    /* 발동 직전(다른 어빌리티를 끊기 전)의 캐릭터 태그. 시작 동작을 고를 때 쓴다 (PreActivate) */
    FGameplayTagContainer ActivationOwnerTags;

    /* 발동 직전에 실행 중이던 다른 콤보 어빌리티의 동작 이름 (끊고 들어온 공격). 없으면 NAME_None (PreActivate) */
    FName ActivationPreviousAction;

    /* 공격 판정 태스크 (서버에서만 만든다) */
    UPROPERTY(Transient)
    TObjectPtr<UROPAbilityTask_HitTrace> HitTraceTask;

    /* 현재 동작에서 판정 구간이 이미 열린 타격 번호들 (서버). 동작이 바뀌면 비운다 */
    TSet<int32> OpenedHitIndices;

    /* 이번 발동이 낙하 공격으로 시작했는지 (ActivateAbility에서 정한다) */
    bool bFallAttack = false;

    /* 이번 낙하 공격의 동작 이름과 착지 섹션 (시작할 때 고른 줄의 값. 착지 때 표를 다시 보지 않는다) */
    FName FallAttackAction;
    FName FallAttackLandSection;

    /* 낙하 공격이 이미 착지 섹션으로 넘어갔는지 (한 번만 넘긴다) */
    bool bFallAttackLanded = false;

    /* 내려찍기 동안 붙인 State.Movement.Immobile을 떼야 하는지 */
    bool bAddedFallAttackImmobileTag = false;

    /* 착지 이벤트가 오지 않을 때를 대비한 확인 타이머 */
    FTimerHandle FallAttackLandCheckTimerHandle;

protected:
    /* 맞았을 때 적용할 데미지 GE (SetByCaller Data.Damage) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Hit")
    TSubclassOf<UGameplayEffect> HitDamageEffectClass;

    /* 스태미나 소모 GE (Instant, Stamina Add, SetByCaller Data.Stat.Player.Stamina = -소모량).
       비워 두면 스태미나를 확인하지도 소모하지도 않는다 (몬스터).
       엔진의 CostGameplayEffectClass와는 별개다 : 그쪽은 발동 시점에 적용되는데 여기서는 타격 시점에 적용한다 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Stamina")
    TSubclassOf<UGameplayEffect> StaminaCostEffectClass;

    /* 몽타주 재생 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo", meta = (ClampMin = "0.1"))
    float ComboMontagePlayRate = 1.f;

    /* 읽을 콤보 표 (액션 그룹 ComboTables의 열쇠). 기본 Combo.Attack */
    UPROPERTY(EditDefaultsOnly, Category = "Combo", meta = (Categories = "Combo"))
    FGameplayTag ComboTableTag;

    /* 낙하 공격 : 착지 이벤트가 오지 않을 때 낙하 모드가 끝났는지 확인하는 간격 (초) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo|Fall Attack", meta = (ClampMin = "0.01"))
    float FallAttackLandCheckInterval = 0.05f;
};
