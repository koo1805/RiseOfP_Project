// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Character/Components/ROPMovementPrediction.h>
#include <GameplayTagContainer.h>
#include <AI/Defines/ROPAIStructs.h>
#include "ROPCharacterMovementComponent.generated.h"

class UAbilitySystemComponent;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnActiveMovementStateChanged, EROPMovementStateFlags /*OldMovementStateFlags*/, EROPMovementStateFlags /*NewMovementStateFlags*/);

/* 서버 : 원격 플레이어의 클라이언트 이동 시각이 되돌려짐 (되돌려진 양, 초). 이 시각으로 무언가를 기록해 둔 쪽이 같은 양만큼 빼서 맞춘다 */
DECLARE_MULTICAST_DELEGATE_OneParam(FOnServerClientMoveTimeStampReset, float /*ResetAmount*/);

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

    /* 이번 프레임에 돌 수 있는 회전량. AI 내비 이동 중이면 그 회전 속도, 아니면 RotationRate */
    virtual FRotator GetDeltaRotation(float DeltaTime) const override;

    /** 이동 직후 업데이트 과정에서 호출*/
    virtual void OnMovementUpdated(float DeltaSeconds, const FVector& OldLocation, const FVector& OldVelocity) override;

    /* 리플리케이션 변수 지정 */
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    /** 서버에서 수신한 이동 입력 플래그를 적용한 뒤 해당 이동을 시뮬레이션한다. 클라이언트 재실행 시에는 PrepMoveFor()에서 복원한 입력을 사용한다. */
    virtual void MoveAutonomous(float ClientTimeStamp, float DeltaTime, uint8 CompressedFlags, const FVector& NewAccel) override;

    /** 조작 중인 머신 : 이번 이동을 만들기 전에 이동 입력으로 끝낼 동작이 있는지 본다 (Move Cancel). */
    virtual void ControlledCharacterMove(const FVector& InputVector, float DeltaSeconds) override;

    /**
     * 루트 모션 중 서버 보정 수신 (조작 중인 클라이언트).
     * 엔진은 클라이언트의 "지금 재생 중인 루트 모션 몽타주" 위치를 서버가 보낸 값으로 맞춘 뒤, 저장된 이동을 재실행하며
     * 몽타주를 다시 전진시킨다. 우리 구조에서는 이것이 두 가지로 깨진다. (2026-12-08 지연 200ms 로그로 확인)
     *  1. 서버 값이 어느 몽타주의 위치인지 구분하지 않는다. 지연이 있으면 보정은 과거 이동에 대한 것이라
     *     클라이언트가 다음 몽타주(콤보 다음 타, 새 공격)로 넘어가 있거나, 서버가 아직 이전 몽타주에 있으면
     *     새 몽타주가 이전 몽타주의 위치로 튄다. (입력 구간이 한꺼번에 열려 콤보가 엉키고 서버가 넘김을 거부한다)
     *  2. 다시 전진시킬 때 "지금의 재생 속도"를 쓴다. 재생 속도 노티파이(Anim Play Rate) 구간에서는 재실행분 전체가
     *     그 배속으로 계산되어 몽타주가 앞서거나 뒤처진다.
     * 서버의 몽타주는 클라이언트 이동의 시간으로 진행되고 시작 / 넘김은 어빌리티 요청으로 맞추므로,
     * 몽타주 시각은 이동 보정으로 맞출 필요가 없다 → 위치 / 회전 보정만 받고 몽타주 위치는 건드리지 않는다.
     */
    virtual void ClientAdjustRootMotionPosition_Implementation(float TimeStamp, float ServerMontageTrackPosition, FVector ServerLoc, FVector_NetQuantizeNormal ServerRotation, float ServerVelZ, FMovementBaseInterfaceData* ServerMovementBaseInterfaceData, FName ServerBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode) override;

    /* 공격 / 회피 중 클라이언트 위치 허용 (AttackClientPositionTolerance 설명 참고). 한도 안이면 오류로 보지 않고, 이어서 클라이언트 위치를 채택한다 */
    virtual bool ServerExceedsAllowablePositionError(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;
    virtual bool ServerShouldUseAuthoritativePosition(float ClientTimeStamp, float DeltaTime, const FVector& Accel, const FVector& ClientWorldLocation, const FVector& RelativeClientLocation, FMovementBaseInterfaceData* ClientMovementBaseInterfaceData, FName ClientBaseBoneName, uint8 ClientMovementMode) override;

    /* 임시 측정용 (ROP.Debug.ComboNet) : 서버 보정을 받은 순간의 클라이언트 위치 / 방향과 서버 위치를 찍는다 */
    virtual void OnClientCorrectionReceived(class FNetworkPredictionData_Client_Character& ClientData, float TimeStamp, FVector NewLocation, FVector NewVelocity, FMovementBaseInterfaceData* NewMovementBaseInterfaceData, FName NewBaseBoneName, bool bHasBase, bool bBaseRelativePosition, uint8 ServerMovementMode, FVector ServerGravityDirection) override;

    /**
     * 서버 : 클라이언트가 이동 시각을 되돌렸다.
     * 이동 시각은 float라 값이 커질수록 정밀도가 떨어지므로, 엔진은 MinTimeBetweenTimeStampResets(240초)를 넘으면 그만큼 빼서 작게 유지한다.
     * 서버는 받은 시각이 크게 작아진 것으로 이를 알아채고 이 함수를 부른 뒤 자기 기준값에서도 같은 양을 뺀다.
     * 저장해 둔 이동 시각(ServerClientMoveTimeStamp)을 같은 양만큼 빼고, 이 시각으로 기록해 둔 쪽에 알린다.
     */
    virtual void OnClientTimeStampResetDetected() override;

    /* 종료 시 ASC 태그 이벤트 연결 해제 */
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /**
     * Focus(타겟잠금) 상태면 이동 방향 대신 잠금 대상 쪽을 목표 회전으로 돌려준다.
     * 실제 회전은 엔진이 RotationRate로 제한하므로 조작 중인 클라이언트와 서버가 같은 방식으로 계산한다.
     */
    virtual FRotator ComputeOrientToMovementRotation(const FRotator& CurrentRotation, float DeltaTime, FRotator& DeltaRotation) const override;

    /* 행동 불능(기절·사망) 상태면 회전하지 않는다 (컨트롤러 방향·이동 방향·잠금 대상 모두) */
    virtual void PhysicsRotation(float DeltaTime) override;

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

    /* 현재 행동 불능(기절·사망) 상태인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsIncapacitated() const;

    /* 현재 이동 정지(상호작용 등) 상태인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsImmobile() const;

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

    /**
     * 서버가 마지막으로 처리한(지금 처리 중인) 원격 플레이어 이동의 클라이언트 시각.
     * 서버의 몽타주는 클라이언트 이동으로 진행되고 노티파이도 그 이동을 처리하는 동안 실행되므로,
     * 노티파이 안에서 읽으면 "그 플레이어의 화면에서 노티파이가 울린 시각"이 된다. (방어 구간 기록이 쓴다)
     * 서버가 원격 플레이어의 이동을 처리한 적이 없으면(몬스터, 리슨 서버의 호스트, 클라이언트) false.
     * 엔진이 이 시각을 주기적으로 되돌린다(MinTimeBetweenTimeStampResets). 받은 시각을 보관해 두고 나중 시각과 비교하려면
     * OnServerClientMoveTimeStampReset에 연결해 되돌려진 양만큼 보관한 시각에서 뺀다.
     */
    bool GetServerClientMoveTimeStamp(float& OutTimeStamp) const;

public:
    FOnActiveMovementStateChanged OnActiveMovementStateChanged;

    /* 서버 : 클라이언트 이동 시각이 되돌려짐 (GetServerClientMoveTimeStamp로 받은 시각을 기록해 둔 쪽이 연결한다) */
    FOnServerClientMoveTimeStampReset OnServerClientMoveTimeStampReset;

private:
    /* MoveAutonomous에서 이동 입력에 대한 플래그 갱신 */
    void OnMoveAutonomous_MovementInputUpdate(const FROPCharacterNetworkMoveData& InNetworkMoveData);

    /**
     * 서버 : 이동을 계산하기 전에 캐릭터 방향(Yaw)을 클라이언트가 그 이동을 시작할 때의 방향으로 맞춘다.
     * 방향이 몇 도만 달라도 루트 모션(공격 몽타주)이 다른 쪽으로 나가 위치 보정이 이어지기 때문이다. (2026-12-08 지연 로그)
     * 서버와 클라이언트의 방향이 달라지는 경우 : 공격이 끝나고 걷기 시작할 때 한 틱 어긋남, 잠금 대상 위치가 지연만큼 다름,
     * 보정 후 재실행에서 회전 워핑이 그대로 재현되지 않음.
     * 위치는 계속 서버가 계산하고 검증한다. 클라이언트가 정하는 것은 바라보는 방향뿐이다.
     * 콘솔 변수 ROP.Net.ClientFacing 0 으로 끌 수 있다 (비교 시험용).
     */
    void OnMoveAutonomous_FacingUpdate(const FROPCharacterNetworkMoveData& InNetworkMoveData);

    /**
     * Move Cancel (이동 허용 구간에서 이동 입력으로 동작 끝내기).
     *
     * 동작(공격 / 회피) 몽타주의 뒷부분에는 이동 허용 구간(InputWindow.Allow.Move)이 있다. 그 구간에서 이동 입력이 들어오면
     * 동작을 끝내고 평소 이동으로 돌아간다. "언제 걷기로 넘어가는가"가 서버와 클라이언트에서 같은 이동이어야 하므로
     * 따로 통보하지 않고 이동 패킷에 MoveCancel 플래그를 실어 보낸다 (질주 / 가드와 같은 방식).
     *
     *  - 조작 중인 머신 (UpdateMoveCancelInput) : 이동을 만들기 직전에, 이동 입력이 있고 구간이 열린 어빌리티가 있으면
     *    그 어빌리티를 끝내고 이번 이동에 플래그를 켠다. 이번 이동부터 루트 모션이 아니라 입력으로 움직인다.
     *  - 서버 (OnMoveAutonomous_MoveCancel) : 플래그가 실린 이동을 처리하기 직전에 같은 방식으로 끝낸다.
     *    서버에서도 그 구간이 열려 있어야 끝난다 (클라이언트가 임의로 동작을 끊을 수 없다).
     */
    void UpdateMoveCancelInput(const FVector& InputVector);
    void OnMoveAutonomous_MoveCancel(const FVector& NewAccel);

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

    /**
     * 루트 모션 이동 배율 갱신 (이동을 계산하기 직전, 조작 중인 클라이언트와 서버).
     * 지금 루트 모션을 내는 몽타주의 재생 위치가 "Root Motion Scale (ROP)" 구간 안이면 그 배율을, 아니면 1을
     * 엔진의 ACharacter::SetAnimRootMotionTranslationScale에 넣는다. 엔진이 루트 모션을 뽑을 때 이 값을 이동량에 곱한다.
     * 다른 클라이언트의 화면(SimulatedProxy)은 엔진이 이 값을 복제해 주므로 건드리지 않는다.
     */
    void UpdateAnimRootMotionTranslationScale();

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

    /* 연결된 ASC에 이 입력 플래그를 켜는 태그(MovementInputTagBindings)가 하나라도 있는지 (같은 플래그를 켜는 태그가 여럿일 수 있다) */
    bool HasAnyTagForInputFlag(EROPMovementInputFlags InputFlag) const;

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

private:
    /**
     * 공격 / 회피 중 클라이언트 위치 허용 (서버). State.UseAbility.Attack 또는 State.UseAbility.Dodge 동안 서버가 계산한 위치와 클라이언트가 보낸 위치의 차이가
     * 이 거리(cm) 이내면 보정하지 않고 클라이언트 위치를 받아들인다. 0이면 끔.
     * 몬스터에 붙어 공격 / 회피하면 루트 모션이 몬스터 캡슐에 막히는 위치가 서버와 클라이언트에서 달라서(몬스터 위치가 지연만큼 다름)
     * 보정이 계속 이어진다. 계산을 맞춰서는 없앨 수 없는 차이라 한도 안에서 클라이언트를 따른다.
     * 한도를 넘는 차이(순간이동 등)는 평소처럼 서버가 보정한다. 콘솔 변수 ROP.Net.AttackClientPosition 0 으로 끌 수 있다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Attack Position Leniency", meta = (ClampMin = "0.0"))
    float AttackClientPositionTolerance = 30.f;

    /* 받아들인 차이의 누적 상한(cm). 누적이 이 값을 넘으면 그동안은 평소처럼 보정한다 (조금씩 밀어 멀리 가는 것 방지) */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Attack Position Leniency", meta = (ClampMin = "0.0"))
    float AttackClientPositionBudget = 500.f;

    /* 누적이 줄어드는 속도(cm/초). 길게 보면 이 속도 이상으로는 위치를 밀 수 없다 */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Attack Position Leniency", meta = (ClampMin = "0.0"))
    float AttackClientPositionBudgetRecoverRate = 250.f;

    /* 지금까지 받아들인 차이의 누적 (서버, 시간이 지나면 줄어든다) */
    float AttackClientPositionAccumulated = 0.f;

    /* 이번 이동에서 받아들이기로 한 차이. ServerExceedsAllowablePositionError가 정하고 ServerShouldUseAuthoritativePosition이 쓴다 */
    float PendingAcceptedClientError = -1.f;

private:
    /* 서버가 마지막으로 처리한 원격 플레이어 이동의 클라이언트 시각 (GetServerClientMoveTimeStamp) */
    float ServerClientMoveTimeStamp = 0.f;
    bool bHasServerClientMoveTimeStamp = false;


#pragma region SetNavi
    /* 네비메시로 대상을 쫓아가게 만드는 함수. (몽타주 노티파이 UseNavi에서 서버만 사용한다.)
       도착 처리는 하지 않는다 : 다음 스킬로 넘어가는 건 몽타주의 연결 구간(거리 조건)이 맡는다. */
public:
    void StartAINavi(const FROPAINaviRequest& Request);
    void EndAINavi();

private:
    /* AI Navi 이동 여부 */
    bool bIsUsingAINavi = false;

    /* AI Navi 이동시 이동속도 */
    float MaxAINaviMoveSpeed = 0.0f;

    /* AI Navi 이동시 회전속도 (도/초, 0 = 원래 RotationRate 사용). GetDeltaRotation이 본다 */
    float AINaviTurnSpeed = 0.0f;
#pragma endregion
};
