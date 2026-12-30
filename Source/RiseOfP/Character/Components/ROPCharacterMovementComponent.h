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

    /* 줄에 끌려 날아가다 벽에 막히면 벽을 타고 미끄러지지 않고 그 자리에서 멈춘다 (원작과 같음) */
    virtual void HandleImpact(const FHitResult& Hit, float TimeSlice = 0.f, const FVector& MoveDelta = FVector::ZeroVector) override;
    virtual FVector ComputeSlideVector(const FVector& Delta, const float Time, const FVector& Normal, const FHitResult& Hit) const override;

    /* 다른 플레이어의 화면에서 이번 프레임만큼 움직인다. 날아가는 캐릭터가 도착점을 지나치지 않게 한다 */
    virtual void MoveSmooth(const FVector& InVelocity, const float DeltaSeconds, FStepDownResult* OutStepDownResult = nullptr) override;

    /* 피격 넉백 거리를 이번 이동의 몽타주 루트 모션에 더한다 */
    virtual void TickCharacterPose(float DeltaTime) override;

    /**
     * 공중 조작 (낙하 중 이동 입력이 속도를 바꾸는 정도).
     * 떨어지는 속도가 "MinFallingHeightFromFloor만큼 떨어졌을 때의 속도"를 넘으면 조작을 0으로 한다.
     *  - 낮은 턱·계단을 내려설 때는 평소처럼 조작된다 (AirControl 값 그대로).
     *  - 그보다 높이 떨어지면 떨어지기 시작한 방향과 속도로만 움직이고 방향키는 먹지 않는다.
     * 속도(Velocity)는 이동 기록에 실려 서버·조작 중인 클라이언트·보정 후 재실행이 모두 같은 값으로 계산하므로
     * 입력 플래그나 태그 없이 같은 결과가 나온다. (낙하 Ability의 태그로 막으면 서버 발동이 이동 하나 늦는 만큼 어긋난다)
     */
    virtual FVector GetAirControl(float DeltaTime, float TickAirControl, const FVector& FallAcceleration) override;

public:
    /**
     * 캐릭터가 자신의 ASC를 알게 된 시점에 호출한다. (플레이어: PlayerState 지정 시)
     * 이동 입력 플래그에 대응하는 태그들의 추가/제거 이벤트에 연결하고, 현재 태그 상태를 한 번 반영한다.
     *  - State.Sprint.InputPress      -> 입력 플래그 Sprint
     *  - State.Guard.InputPress         -> 입력 플래그 Guard
     *  - State.Action (및 하위 태그)  -> 입력 플래그 Action
     *  - State.UseAbility (및 하위 태그) -> 입력 플래그 UseAbility
     *  - State.Reaction (및 하위 태그)   -> 입력 플래그 Reaction (낙하·착지 등)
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

    /* 현재 반응 중(낙하·착지 등)인지 여부 반환 (이동 상태 플래그 기준) */
    UFUNCTION(BlueprintCallable, Category = "ROP | Locomotion")
    bool IsReacting() const;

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

    /**
     * 지금부터 WithinSeconds초 안에 실제로 질주 이동을 했는지 (질주 공격 판정용).
     * 조작 중인 클라이언트와 서버가 각자 자기 이동으로 기록한 시각을 본다 (RecordSprintMove).
     * 시각은 그 머신의 월드 시간이라 머신끼리 비교하지 않는다.
     */
    bool WasSprintMovingWithin(float WithinSeconds) const;

public:
    /* 현재 이동 입력 플래그(입력 의도) 반환 */
    FORCEINLINE EROPMovementInputFlags GetMovementInputFlags() const { return MovementInputFlags; }

    /* 현재 이동 상태 플래그(실제 상태) 반환 */
    FORCEINLINE EROPMovementStateFlags GetMovementStateFlags() const { return MovementStateFlags; }

    /**
     * 지금 진행 중인 낙하에서 이 머신이 낙하 시작(Event.Character.Movement.FallStart)을 이미 알렸는지.
     * 낙하 모드에 들어간 이동과 낙하 시작을 알리는 이동은 다를 수 있다 (턱 모서리에 캡슐이 걸쳐 있는 동안은 알리지 않는다).
     * 서버의 낙하 Ability가 "자기 쪽 낙하 시작을 기다릴지"를 정할 때 쓴다.
     */
    FORCEINLINE bool HasNotifiedFallStart() const { return bTrackingFall && bFallStartSent; }

    /* 현재 실제 수행중인 이동 상태 반환(Authority 전용) */
    FORCEINLINE EROPMovementStateFlags GetActiveMovementStateFlags() const { return ActiveMovementStateFlags; }

    /**
     * 서버 : 마지막 안전 지점 (낙사했을 때 되돌릴 자리). 기록이 없으면 false.
     * 걸을 수 있는 고정된 바닥에 서 있을 때 SafeGroundRecordInterval마다 기록하고, 가장 최근 기록의 하나 앞 기록을 돌려준다
     * (떨어지기 직전의 낭떠러지 끝이 아니라 조금 안쪽 자리가 되게).
     */
    bool GetLastSafeGroundTransform(FVector& OutLocation, FRotator& OutRotation) const;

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

    /**
     * 서버 : 원격 플레이어의 이동 패킷에 Reaction 입력 플래그가 처음 실린 이동을 처리하기 직전.
     * 낙하 Ability가 이때 하던 행동을 끊는다 (클라이언트가 행동을 끊은 뒤의 첫 이동과 같은 이동).
     */
    FSimpleMulticastDelegate OnServerReactionInputStarted;

    /* 서버 : 지금 처리하는(마지막으로 처리한) 원격 플레이어 이동에 Reaction 입력 플래그가 실려 있는지 */
    FORCEINLINE bool HasServerReactionInput() const { return bServerPrevReactionInput; }

    /* 서버 : 원격 플레이어의 이동 패킷에 WireFly 입력 플래그가 처음 실린 이동을 처리하기 직전. 이때 시작한 이동은 그 이동부터 적용된다 */
    FSimpleMulticastDelegate OnServerWireFlyInputStarted;

    /**
     * 줄에 끌려 날아가기 (UROPAbilityTask_WireFly)
     *  - Begin : 이동을 적용한다. 조작 중인 머신은 다음 이동부터 날아가는 중이라는 표시(WireFly 입력 플래그)를 싣는다.
     *            EndLocation은 도착할 때의 캡슐 중심이고, 서버가 다른 플레이어의 화면에 알린다.
     *  - End   : 그 자리에서 멈춘다. 조작 중인 머신이 부르고, 서버는 표시가 빠진 이동을 처리하기 직전에 스스로 부른다.
     */
    void BeginWireFly(const TSharedPtr<FRootMotionSource>& FlyForce, const FVector& EndLocation);
    void EndWireFly();

    /* 날아가는 중인지. 다른 플레이어의 화면에서도 쓸 수 있다 */
    bool IsWireFlying();

    /* 이번 날아가기에서 벽이나 턱에 막혔는지 (조작 중인 머신) */
    FORCEINLINE bool IsWireFlyBlocked() const { return bWireFlyBlocked; }

    /**
     * 서버 : 원격 플레이어가 곧 날아가거나 날아가는 중인지.
     * 이때 맞으면 서버는 클라이언트가 멈춘 이동까지 기다렸다가 피격 동작을 시작한다 (UROPGA_HitReact).
     * 바로 멈추면 클라이언트가 이미 앞서 날아간 만큼(35 m/s x 왕복 지연) 뒤로 당겨진다.
     */
    FORCEINLINE bool IsServerWireFlyExpected() const { return bServerWireFlyPending || bServerPrevWireFlyInput || bServerPrevWireSmashInput; }
    FORCEINLINE void SetServerWireFlyPending(bool bPending) { bServerWireFlyPending = bPending; }

    /* 서버 : 원격 플레이어의 이동 패킷에 WireSmash 입력 플래그가 처음 실린 이동을 처리하기 직전 */
    FSimpleMulticastDelegate OnServerWireSmashInputStarted;

    /**
     * 점프 스매시로 뜨기 (UROPGA_PuppetString)
     *  - Begin : 다음 이동부터 비행 모드로 계산해 몽타주 루트 모션의 높이 이동을 따른다.
     *            조작 중인 머신이 떠 있는 동안 이동마다 표시(WireSmash 입력 플래그)를 싣고, 몽타주가 FallTime을 지나면 뺀다. 서버는 표시를 따른다.
     *  - End   : 동작이 끝나거나 끊겼다. 아직 떠 있으면 그 자리에서 떨어진다.
     */
    void BeginWireSmash(const UAnimMontage* Montage, float FallTime);
    void EndWireSmash();

    /**
     * 피격 몽타주의 루트 모션 이동 배율 (UROPGA_HitReact, 서버와 조작 중인 클라이언트가 각자 부른다).
     * 이 몽타주가 루트 모션을 내는 동안에만 곱한다. 몽타주의 "Root Motion Scale (ROP)" 구간 배율과도 곱해진다.
     */
    void SetHitReactRootMotionScale(const UAnimMontage* Montage, float Scale);
    void ClearHitReactRootMotionScale();

    /**
    * 피격 몽타주가 재생되는 동안 Knockback(월드, cm)만큼 Duration 동안 밀어낸다. SetHitReactRootMotionScale 다음에 부른다.
    *  - 몬스터   : 서버가 몽타주의 루트 모션에 더한다 (TickCharacterPose)
    *  - 플레이어 : 조작 중인 머신이 직접 민다 (ApplyPlayerKnockback). 기본 가드 피격은 루트 모션이 없어 위 방식으로는 밀리지 않는다
    *               서버는 원격 플레이어를 밀지 않고, 이 거리만큼 클라이언트 위치를 더 받아들인다
    */
    void SetHitReactKnockback(const FVector& Knockback, float Duration);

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
    /* Guard Cancel (가드 구간에서 가드 키로 동작 끝내기) 도 같은 통로를 쓴다.
     * 가드는 어빌리티가 새로 발동하는 것이 아니라 상태이므로, 동작을 끝내기만 하면 ResolveMovementStateFlags가 가드를 켠다.
     * 구간은 InputWindow.Apply.Guard, 플래그는 GuardCancel. */
    void UpdateMoveCancelInput(const FVector& InputVector);
    void OnMoveAutonomous_MoveCancel(const FVector& NewAccel);

    /* OnMovementUpdated 후 상태 플래그 업데이트 (Authority 전용) */
    void OnPostUpdateMoveStateFlags();

    /* 지금 이동이 실제 질주 이동인지 : 질주 상태 + 지면 + 이동 입력 + 최소 속도(MinSprintDrainSpeed) */
    bool IsSprintMoving() const;

    /* 실제 질주 이동이면 그 시각을 기록한다 (조작 중인 클라이언트와 서버, OnMovementUpdated.
       보정 후 재실행은 과거 이동을 다시 계산하는 것이라 기록하지 않는다) */
    void RecordSprintMove();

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

    /* 조작 중인 머신 : 이번 이동에 점프 스매시로 떠 있는 표시를 실을지 정한다 */
    void UpdateWireSmashInput();

    /* 이번 이동의 표시에 맞게 비행 모드로 바꾸거나 떨어지게 한다 (서버, 조작 중인 머신, 재실행) */
    void UpdateWireSmashMode(float DeltaSeconds);

    /* 지금 루트 모션을 내는 몽타주가 점프 스매시의 몽타주면 그 재생 정보. 끊겼으면 nullptr */
    const FAnimMontageInstance* GetWireSmashMontageInstance() const;

    /**
     * 낙하 추적 (이동 하나가 끝날 때마다, 조작 중인 머신과 서버. 보정 후 재실행과 다른 클라이언트의 화면은 제외).
     * 낙하 모드(MOVE_Falling)에 들어가면 가장 높았던 지점을 기억하고, 발밑 MinFallingHeightFromFloor 안에 바닥이 없으면
     * Event.Character.Movement.FallStart를 한 번 보낸다. (낮은 턱·계단을 내려갈 때는 보내지 않는다)
     * 낙하 모드가 끝나면, FallStart를 보낸 낙하에 한해 Event.Character.Movement.Landed를 보낸다. (EventMagnitude = 떨어진 높이 cm)
     * 어빌리티(낙하 / 착지)가 이 이벤트로 발동한다. 이동 컴포넌트는 몽타주나 어빌리티를 직접 건드리지 않는다.
     */
    void UpdateFallTracking(const FVector& OldLocation);

    /**
     * 틈에 끼였을 때 스스로 빠져나오기 (이동 하나가 끝날 때마다, 조작 중인 클라이언트와 서버. 보정 후 재실행과 다른 클라이언트의 화면은 제외).
     * 바위 사이처럼 바닥보다 좁은 틈에 캡슐이 걸치면 걷기와 낙하를 계속 오가며 제자리에 머문다. 낙하 중에는 턱을 오를 수 없어 스스로 못 나온다.
     * 이동 입력이 있는데 UnstuckTime 동안 UnstuckRadius 안에 머물렀고, 발 중심 아래가 비어 있으면(IsOverGap) 끼인 것으로 본다.
     * (벽에 대고 걷는 것은 발밑에 바닥이 있으므로 해당하지 않는다.
     *  낙하 모드였는지로 판단하면 안 된다 : 모드가 바뀌는 순간이 들쭉날쭉해서 서버와 클라이언트의 판단이 갈렸다)
     * 조작 중인 머신이 끼였다고 판단하면 다음 이동에 Unstuck 입력 플래그를 싣는다. 실제로 빠져나오는 것은 ExecuteUnstuck.
     */
    void UpdateUnstuck(float DeltaSeconds);

    /* Unstuck 플래그가 실린 이동을 계산하기 직전에 가까운 바닥으로 옮긴다 (조작 중인 클라이언트, 보정 후 재실행, 서버가 같은 이동에서 한다).
       서버는 자기 쪽에서도 끼여 있었는지 확인하고, 아니면 무시한다 */
    void ExecuteUnstuck();

    /* 캡슐 중심이 Location일 때 발 중심 아래가 깊게(UnstuckGapDepth) 비어 있는지. 캡슐 가장자리만 걸쳐 있다는 뜻이다 */
    bool IsOverGap(const FVector& Location) const;

    /* 끼인 자리에서 가장 가까운 안정된 바닥을 찾는다 (누른 방향부터). 없으면 false */
    bool FindUnstuckLocation(FVector& OutLocation) const;

    /* 발밑 Distance(cm) 안에 바닥이 있는지 (캡슐 모양을 아래로 쓸어 봄, 캡슐의 충돌 설정 기준, 다른 캐릭터는 바닥으로 치지 않는다) */
    bool HasFloorWithin(float Distance) const;

    /* 서버 : 안전 지점 기록 (이동 하나가 끝날 때마다. 조건이 맞고 기록 간격이 지났을 때만 기록한다) */
    void UpdateSafeGroundTracking();

    /* Owner의 ASC로 이동 이벤트를 보낸다 (Instigator / Target = Owner) */
    void SendMovementGameplayEvent(const FGameplayTag& EventTag, float Magnitude) const;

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

    /* 줄에 끌려 날아가는 동안의 도착점 (캡슐 중심, 0이면 날아가는 중이 아님). 서버 -> 다른 클라이언트(SimulatedProxy)로 복제된다.
       그 화면은 새 위치를 받기 전까지 마지막 속도로 계속 밀고 나가므로, 도착점을 모르면 1m 넘게 지나쳤다가 돌아온다 */
    UPROPERTY(Replicated)
    FVector_NetQuantize10 WireFlyEndLocation = FVector::ZeroVector;

    /* 마지막으로 실제 질주 이동을 한 월드 시각 (조작 중인 클라이언트와 서버 각자, 음수 = 없음) */
    double LastSprintMoveTime = -1.0;

    /* 직전 이동이 질주 이동이었는지 (확인용 로그가 시작 / 끝을 찍을 때만 쓴다) */
    bool bWasSprintMoving = false;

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

    /* Focus(타겟잠금) 상태에서 대상 쪽으로 도는 보간 속도 (0 = 보간 없이 원래 RotationRate로 일정하게 돈다).
       회전 속도(도/초) = 남은 각도 × 이 값. 클수록 빨리 따라붙고, 작을수록 천천히 부드럽게 돈다.
       원작 값은 데이터에 없는 추정값 (원작은 45도 넘게 어긋나면 턴 몽타주를 쓰는 것으로 보임) */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float FocusRotationInterpSpeed = 6.f;

    /* Focus 보간 회전의 최소 속도 (도/초). 남은 각도가 작아져도 이 속도 밑으로는 느려지지 않는다 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float FocusRotationMinRateYaw = 30.f;

    /* 질주 상태를 판단하는 최소 수평 속도 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Property")
    float MinSprintDrainSpeed = 200.f;

    /* 낙하로 치는 최소 높이(cm). 발밑 이 거리 안에 바닥이 있으면 낙하 동작을 시작하지 않는다.
       원작 값 80 (캐릭터 BP MinFallingHeightFromFloor, FallingMotionTransitionInfo _least_landing_height) */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Falling", meta = (ClampMin = "0.0"))
    float MinFallingHeightFromFloor = 80.f;

    /* 켜면 MinFallingHeightFromFloor만큼 떨어진 뒤부터 공중 조작을 막는다 (GetAirControl). 끄면 AirControl 값 그대로 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Falling")
    bool bBlockAirControlWhileFalling = true;

private:
    /* 낙하 추적 상태 (UpdateFallTracking, 각 머신이 따로 가진다) */
    bool bTrackingFall = false;      /* 낙하 모드에 들어와 있다 */
    bool bFallStartSent = false;     /* 이번 낙하에서 FallStart를 보냈다 */
    double FallApexZ = 0.0;          /* 이번 낙하에서 가장 높았던 캡슐 중심 높이 */

private:
    /* 안전 지점을 기록하는 간격 (초). 되돌릴 때는 하나 앞 기록을 쓰므로 떨어지기 1 ~ 2 간격 전의 자리로 돌아간다 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Falling", meta = (ClampMin = "0.1"))
    float SafeGroundRecordInterval = 1.f;

    /* 안전 지점 기록 한 칸 (서버) */
    struct FSafeGroundRecord
    {
        FVector Location = FVector::ZeroVector;
        FRotator Rotation = FRotator::ZeroRotator;
        bool bValid = false;
    };

    /* [0] = 가장 최근, [1] = 그 앞 */
    FSafeGroundRecord SafeGroundRecords[2];

    /* 마지막으로 기록한 월드 시각 (음수 = 없음) */
    double LastSafeGroundRecordTime = -1.0;

private:
    /* 이동 입력이 있는데 이 시간(초) 동안 제자리면 끼인 것으로 본다. 0이면 기능을 끈다 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Unstuck", meta = (ClampMin = "0.0"))
    float UnstuckTime = 0.3f;

    /* 이 거리(cm) 안에 머물러 있으면 제자리로 친다 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Unstuck", meta = (ClampMin = "1.0"))
    float UnstuckRadius = 15.f;

    /* 빠져나갈 바닥을 찾는 최대 수평 거리(cm) */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Unstuck", meta = (ClampMin = "20.0"))
    float UnstuckSearchDistance = 130.f;

    /* 빠져나갈 바닥의 최대 높이 차(cm). 평소 오를 수 있는 턱(MaxStepHeight)보다 조금 높게 둔다 */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Unstuck", meta = (ClampMin = "0.0"))
    float UnstuckMaxHeight = 60.f;

    /* 발 중심 아래가 이보다 깊게 비어 있으면 틈 위에 걸쳐 있는 것으로 본다 (cm) */
    UPROPERTY(EditDefaultsOnly, Category = "Locomotion | Unstuck", meta = (ClampMin = "1.0"))
    float UnstuckGapDepth = 25.f;

    /* 끼임 추적 상태 (UpdateUnstuck, 각 머신이 따로 가진다) */
    FVector UnstuckAnchor = FVector::ZeroVector;    /* 제자리인지 재는 기준 위치 */
    float UnstuckElapsed = 0.f;                     /* 기준 위치에 머문 시간 */
    bool bUnstuckRequested = false;                 /* 조작 중인 머신 : 다음 이동에 Unstuck 플래그를 싣는다 */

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
    /**
     * Move Cancel 요청이 왔는데 서버의 이동 허용 구간이 아직 열리지 않았을 때 기다리는 시간(초, 서버).
     * 이 시간 안에 구간이 열리는 이동에서 동작을 끝낸다. 지나면 요청을 버린다. 0이면 기다리지 않는다.
     */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Move Cancel", meta = (ClampMin = "0.0"))
    float MoveCancelWindowWaitTime = 0.2f;

    /* 기다리는 Move Cancel 요청의 만료 시각 (서버 월드 시간, 음수 = 없음) */
    double PendingMoveCancelExpireTime = -1.0;

    /* 기다리는 요청의 종류 (MoveCancel 또는 GuardCancel) */
    EROPMovementInputFlags PendingCancelInput = EROPMovementInputFlags::None;

    /* 서버가 Move Cancel을 기다렸다 끝낸 뒤, 클라이언트 위치를 받아들이는 시간(초). 한도는 공격 중 위치 채택과 같다 */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Move Cancel", meta = (ClampMin = "0.0"))
    float MoveCancelLeniencyTime = 0.3f;

    /* 위 시간이 끝나는 시각 (서버 월드 시간, 음수 = 없음) */
    double MoveCancelLeniencyEndTime = -1.0;

    /**
     * 서버가 먼저 시작하는 동작(기절, 일어나기)의 상태 태그가 빠진 뒤에도 클라이언트 위치를 받아들이는 시간(초).
     * 그런 동작은 클라이언트의 몽타주가 지연만큼 늦게 시작해 지연만큼 늦게 끝난다. 서버에서 태그가 빠진 뒤에도
     * 클라이언트는 그동안 몽타주의 남은 루트 모션으로 움직인다. 왕복 지연보다 길게 둔다
     * (2026-12-20 : 0.4초로 뒀더니 편도 지연 200ms(왕복 0.4초)에서 유예가 끝난 직후 일어나기 끝부분에 2 ~ 6 cm 보정이 남았다)
     */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Attack Position Leniency", meta = (ClampMin = "0.0"))
    float ServerDrivenMotionLeniencyTailTime = 0.75f;

    /* 위 상태 태그가 마지막으로 붙어 있던 시각 (서버 월드 시간, 음수 = 없음). ServerExceedsAllowablePositionError가 갱신한다 */
    double LastServerDrivenMotionTime = -1.0;

    /* 줄에 끌려 날아가던 마지막 시각 (서버). 내려서는 순간의 이동 모드 차이를 받아들이는 데 쓴다 */
    double LastServerWireFlyTime = -1.0;

    /* 피격 중(State.Reaction.Hit) 한 번에 받아들이는 위치 차이(cm)
     * 피격 몽타주와 넉백은 KnockbackPositionAllowance로 따로 받아들인다. 이 값은 그 밖의 차이에 쓴다
     * 클라이언트는 피격 통보가 올 때까지 하던 공격으로 이동 한 번에 50cm 넘게 나아가기도 한다
     * 누적 상한은 AttackClientPositionBudget을 같이 쓴다
     */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Attack Position Leniency", meta = (ClampMin = "0.0"))
    float HitReactClientPositionTolerance = 100.f;

    /* 서버 : 직전에 처리한 원격 플레이어 이동의 Reaction 입력 플래그 */
    bool bServerPrevReactionInput = false;

    /* 서버 : 직전에 처리한 원격 플레이어 이동의 WireFly 입력 플래그 */
    bool bServerPrevWireFlyInput = false;

    /* 서버 : 날아가는 동작은 시작했고 출발 표시를 기다리는 중 */
    bool bServerWireFlyPending = false;

    /* 지금 날아가기에 쓰는 Root Motion Source (없으면 0), 막혔는지 */
    uint16 WireFlySourceID = 0;
    bool bWireFlyBlocked = false;

    /* 서버 : 직전에 처리한 원격 플레이어 이동의 WireSmash 입력 플래그 */
    bool bServerPrevWireSmashInput = false;

    /* 점프 스매시 중인지, 그 몽타주와 떨어지기 시작하는 위치 */
    bool bWireSmashing = false;
    TWeakObjectPtr<const UAnimMontage> WireSmashMontage;
    float WireSmashFallTime = 0.f;

    /* 내려찍기 시작한 뒤 이만큼(초)은 낙하로 치지 않는다. 바닥에 닿기 전에 낙하 Ability가 동작을 끊지 않게 한다 */
    float WireSmashFallGraceTime = 0.f;

    /* 피격 몽타주와 그 루트 모션 이동 배율 */
    TWeakObjectPtr<const UAnimMontage> HitReactScaleMontage;
    float HitReactRootMotionScale = 1.f;

    /* 피격 넉백 : 속도(월드, cm/s)와 남은 시간(초) */
    FVector HitReactKnockbackVelocity = FVector::ZeroVector;
    float HitReactKnockbackTimeRemaining = 0.f;

    /* 플레이어를 조작 중인 머신에서 이번 이동 몫만큼 민다. 바닥에 있을 때만 */
    void ApplyPlayerKnockback(float DeltaSeconds);

    /* 서버에서 다른 머신이 조작하는 플레이어인지 */
    bool IsServerRemotePlayer() const;

    /* 서버 : 원격 플레이어의 클라이언트 위치를 Distance(cm)만큼 더 받아들인다. Duration은 움직이는 시간(초) */
    void AddKnockbackAllowance(float Distance, float Duration);
    
    /* 서버 : 원격 플레이어가 밀려서 생기는 위치 차이를 받아들일 남은 거리(cm)와 끝나는 시각 */
    float KnockbackPositionAllowance = 0.f;
    double KnockbackPositionAllowanceEndTime = -1.0;

    /* 이번 이동에서 밀림으로 받아들이기로 한 차이 (PendingAcceptedClientError와 함께 쓴다) */
    float PendingAcceptedKnockback = 0.f;

    /* 밀림 시간이 지난 뒤에도 클라이언트의 이동이 도착할 때까지 기다리는 시간(초). 왕복 지연보다 길게 둔다 */
    UPROPERTY(EditDefaultsOnly, Category = "Network | Attack Position Leniency", meta = (ClampMin = "0.0"))
    float KnockbackPositionAllowanceTime = 1.f;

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
