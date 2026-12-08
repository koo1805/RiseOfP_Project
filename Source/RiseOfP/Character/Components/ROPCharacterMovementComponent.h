// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Character/Components/ROPMovementPrediction.h>
#include <GameplayTagContainer.h>
#include "ROPCharacterMovementComponent.generated.h"

class UAbilitySystemComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnActiveMovementStateChanged, EROPMovementStateFlags /*OldMovementStateFlags*/, EROPMovementStateFlags /*NewMovementStateFlags*/);

/**
 * @class UROPCharacterMovementComponent
 * @brief 캐릭터 이동 및 Locomotion 상태 관리
 * @author KJY
 */

UCLASS()
class RISEOFP_API UROPCharacterMovementComponent : public UCharacterMovementComponent
{
	GENERATED_BODY()

    friend class FROPSavedMove_Character;

public:
    UROPCharacterMovementComponent();
	
private:
    /* 커스텀 네트워크 예측 데이터 반환 */
    virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;

    /** 서버 보정으로 SavedMove를 재실행하는 동안 현재 이동 입력/상태 플래그를 보존하고, 재실행이 끝나면 복원한다. */
    virtual bool ClientUpdatePositionAfterServerUpdate() override;

    /** 이동 직전에 입력 플래그로부터 실제 이동 상태 플래그를 결정한다. (클라이언트 예측, 서버, 재실행 모두에서 호출) */
    virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;

    /* Locomotion 상태에 따른 최대 걷기 속도 분기 반환 */
    virtual float GetMaxSpeed() const override;

    /** 이동 직후 업데이트 과정에서 호출*/
    virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;

    /* 리플리케이션 변수 지정 */
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** 서버에서 수신한 이동 입력 플래그를 적용한 뒤 해당 이동을 시뮬레이션한다. 클라이언트 재실행 시에는 PrepMoveFor()에서 복원한 입력을 사용한다. */
    virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;

    /* 종료 시 ASC 태그 이벤트 연결 해제 */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /**
     * Focus(타겟잠금) 상태면 이동 방향 대신 잠금 대상 쪽을 목표 회전으로 돌려준다.
     * 실제 회전은 엔진이 RotationRate로 제한하므로 조작 중인 클라이언트와 서버가 같은 방식으로 계산한다.
     */
    virtual FRotator ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const override;

public:
    /**
     * 캐릭터가 자신의 ASC를 알게 된 시점에 호출한다. (플레이어: PlayerState 지정 시)
     * 이동 입력 플래그에 대응하는 태그들의 추가/제거 이벤트에 연결하고, 현재 태그 상태를 한 번 반영한다.
     *  - State.Sprint.InputPress      -> 입력 플래그 Sprint
     *  - State.Guard.InputPress         -> 입력 플래그 Guard
     *  - State.Action (및 하위 태그)  -> 입력 플래그 Action
     *  - State.UseAbility (및 하위 태그) -> 입력 플래그 UseAbility
     *  - State.TargetLock             -> 입력 플래그 Focus
     * 어빌리티는 태그만 붙이면 되고, 이동 컴포넌트를 직접 호출하지 않는다.
     * 이미 다른 ASC에 연결되어 있으면 먼저 해제한다.
     */
    void BindAbilitySystem(UAbilitySystemComponent* InAbilitySystemComponent);

    /* ASC 태그 이벤트 연결 해제 (PlayerState 해제, 종료 시) */
    void UnbindAbilitySystem();

    /* 현재 행동 중 걷기 상태인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsActionWalking() const;

    /* 현재 가드 이동 상태인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsGuarding() const;

    /* 현재 전신 어빌리티(공격 등) 실행 중인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsUsingAbility() const;

public:
    /* 현재 실제로 질주 상태인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsSprinting() const;

public:
    /* 현재 이동 입력 플래그(입력 의도) 반환 */
    FORCEINLINE EROPMovementInputFlags GetMovementInputFlags() const { return MovementInputFlags; }

    /* 현재 이동 상태 플래그(실제 상태) 반환 */
    FORCEINLINE EROPMovementStateFlags GetMovementStateFlags() const { return MovementStateFlags; }

    /* 현재 실제 수행중인 이동 상태 반환(Authority 전용) */
    FORCEINLINE EROPMovementStateFlags GetActiveMovementStateFlags() const { return ActiveMovementStateFlags; }

public:
    FOnActiveMovementStateChanged OnActiveMovementStateChanged;

private:
    /* MoveAutonomous에서 이동 입력에 대한 플래그 갱신 */
    void OnMoveAutonomous_MovementInputUpdate(const FROPCharacterNetworkMoveData& InNetworkMoveData);

    /* OnMovementUpdated 후 상태 플래그 업데이트 (Authority 전용) */
    void OnPostUpdateMoveStateFlags();

    /**
     * 실제 수행 중인 이동 상태 플래그 변경 (Authority 전용).
     * 값이 바뀌면 OnActiveMovementStateChanged를 알리고, 상태별 시작/종료 시 Owner의 ASC로 GameplayEvent를 보낸다.
     *  - Sprint : Event.Character.Movement.SprintStart / SprintEnd (실제로 질주 이동 중일 때)
     *  - Guard  : Event.Character.Movement.GuardStart / GuardEnd   (실제로 가드 상태일 때, 정지 포함)
     */
    void SetActiveMovementStateFlags(EROPMovementStateFlags NewActiveFlags);

    /* 이동 입력 플래그와 조건으로부터 이동 상태 플래그를 결정 */
    EROPMovementStateFlags ResolveMovementStateFlags() const;

    /* 질주 차단 태그(State.Sprint.Block 및 하위 태그) 보유 여부 */
    bool IsSprintBlocked() const;

    /* Owner의 ASC가 지정한 태그(하위 태그 포함)를 가졌는지 여부 */
    bool HasOwnerGameplayTag(const FGameplayTag& Tag) const;

    /* Owner의 타겟잠금 컴포넌트가 가진 대상 위치. 컴포넌트나 대상이 없으면 false (이 머신이 아는 값 기준) */
    bool GetTargetLockLocation(FVector& OutLocation) const;

    /* 감시 중인 태그의 개수가 0 <-> 1 이상으로 바뀔 때 호출. 그 태그에 대응하는 입력 플래그를 켜고 끈다. */
    void OnMovementInputTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 이동 입력 플래그 설정 */
    void SetMovementInputFlag(EROPMovementInputFlags InputFlag, bool bEnable);

private:
    /* 태그 하나와 그 태그가 켜고 끄는 이동 입력 플래그의 연결 정보 */
    struct FMovementInputTagBinding
    {
        FGameplayTag Tag;
        EROPMovementInputFlags InputFlag = EROPMovementInputFlags::None;
        FDelegateHandle EventHandle;
    };

    /* 태그 이벤트에 연결한 ASC와 연결 목록 */
    TWeakObjectPtr<UAbilitySystemComponent> BoundAbilitySystemComponent;
    TArray<FMovementInputTagBinding> MovementInputTagBindings;

    /* Owner의 타겟잠금 컴포넌트 (처음 찾을 때 저장, 없으면 몬스터 등) */
    mutable TWeakObjectPtr<class UROPTargetLockComponent> CachedTargetLockComponent;
    mutable bool bSearchedTargetLockComponent = false;

private:
    /* 커스텀 이동 동기화를 위한 MoveData Container */
    FROPCharacterNetworkMoveDataContainer CustomNetworkMoveDataContainer;

    /* 이동 입력 플래그(입력 의도). 조작하는 클라이언트 -> 서버로 이동 패킷에 실려 전달된다. */
    EROPMovementInputFlags MovementInputFlags = EROPMovementInputFlags::None;

    /* 실제 수행 중인 이동 상태 플래그(이동 직후 결정, Authority 전용).
    상태 플래그가 켜져 있고 실제로 그 이동이 일어나고 있을 때만 켜진다. 스태미나 소모 등에 사용 */
    EROPMovementStateFlags ActiveMovementStateFlags = EROPMovementStateFlags::None;

    /* 이동 상태 플래그(실제 상태). 서버 -> 다른 클라이언트(SimulatedProxy)로 복제된다. */
    UPROPERTY(Replicated)
    EROPMovementStateFlags MovementStateFlags = EROPMovementStateFlags::None;

private:
    /* Sprint 이동 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float SprintMaxWalkSpeed = 700.f;

    /* 기본 이동 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float BaseMaxWalkSpeed = 400.f;

    /* 행동 중 걷기(무기 교체 등) 이동 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float ActionMaxWalkSpeed = 200.f;

    /* 가드 이동 속도. 원작 가드 블렌드 스페이스(BS_Pino_*_Walk_Guard)의 전진 샘플 위치(150)에 맞춘 값 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float GuardMaxWalkSpeed = 150.f;

    /* 질주 상태를 판단하는 최소 수평 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float MinSprintDrainSpeed = 200.f;
};
