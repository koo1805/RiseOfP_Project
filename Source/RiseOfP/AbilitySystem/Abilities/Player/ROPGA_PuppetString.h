// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Player/ROPGA_PlayerLegionArm.h>
#include <AbilitySystem/Defines/ROPPlayerComboStructs.h>
#include <Character/Defines/ROPHitResult.h>
#include "ROPGA_PuppetString.generated.h"

class AROPLegionArm_PuppetString;
class UAbilityTask_WaitDelay;
class UROPAbilityTask_WireFly;
class UROPCharacterMovementComponent;
struct FROPActionProperty_WireFly;

/**
 * 퍼펫 스트링 Ability (원작 SK_PC_Arm_WireAction)
 *
 * 동작을 이어 가는 방식은 다른 리전암과 같고, 발사 몽타주의 노티파이가 보내는 Event.Ability.LegionArm.LaunchWire에서 줄을 쏜다.
 * 조작 중인 클라이언트와 서버가 각자 자기 몽타주에서 이벤트를 받아 쏘므로 본인 화면에는 지연 없이 나간다.
 *
 * 명중 : 서버가 쏘는 순간에 정한다. 줄이 지나가는 길에서 가장 먼저 닿는 적이 맞는다 (벽 뒤는 닿지 않는다).
 *  - 맞음   : 확장(FROPWireHitComboLinkExtension)이 붙은 몽타주 끝 연결로 정해 클라이언트에 바로 알린다. 피해는 갈고리가 닿는 시각에 준다
 *  - 빗나감 : 확장이 없는 연결(실패 동작)로 간다
 * 클라이언트도 같은 방법으로 찾지만 자기 화면의 갈고리를 보내는 데만 쓴다.
 *
 * 짧게 / 길게 : 맞았을 때 키를 떼었으면 끌어오고, 계속 누르고 있으면 대상에게 날아간다.
 *  - 키가 눌려 있는지는 조작 중인 머신만 알므로 그쪽이 정해 서버에 요청한다 (콤보 넘김과 같은 요청). 서버는 자기 판정으로도 맞았는지 확인한다
 *  - 서버가 맞았다고 알려 온 뒤에만 요청하므로 거절되지 않는다. 알림이 구간 안에 오지 않으면 끌어오기로 간다
 *
 * 날아가기 : 대상 앞까지 낮은 포물선으로 옮긴다 (UROPAbilityTask_WireFly). 갈고리가 닿는 때에 출발한다.
 *  - 방향과 거리는 조작 중인 머신이 동작을 시작할 때 정해 서버에 미리 보낸다
 *  - 출발은 이동 패킷에 실은 표시로 알린다. 서버는 그 표시가 처음 실린 이동에서 같이 출발한다
 *
 * 게이지는 맞든 빗나가든 쏘는 순간에 뺀다.
 */
UCLASS()
class RISEOFP_API UROPGA_PuppetString : public UROPGA_PlayerLegionArm
{
    GENERATED_BODY()

protected:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

    /* 줄이 맞았을 때만 가는 연결은 서버가 정한다 */
    virtual bool IsServerDecidedLink(const FROPComboLink& Link) const override;
    virtual bool CheckServerLinkCondition(const FROPComboLink& Link) const override;

    /* 날아가기로 넘어가는 연결은 줄이 맞았을 때만 통과한다 */
    virtual bool CanAdvanceToLink(const FROPComboLink& Link) const override;

    /* 누르고 있는지 확인하는 구간이 열렸을 때와, 그 구간 안에서 서버의 명중 알림이 왔을 때 확인한다 */
    virtual void OnInputWindowOpened(const FGameplayTag& WindowTag) override;
    virtual void OnFollowUpReceived() override;

    virtual void OnComboAdvanced(const FName& NewAction) override;

private:
    UFUNCTION()
    void OnLaunchWireEvent(FGameplayEventData Payload);

    /* 줄이 맞았고 키를 계속 누르고 있으면 날아가기로 넘어간다 (조작 중인 머신) */
    void TryStartFly();

    /* 이 동작이 날아가는 동작이면 그 값. 아니면 nullptr */
    const FROPActionProperty_WireFly* FindWireFly(const FName& ActionName) const;

    /* 날아가는 동작이 시작됐다. 조작 중인 머신은 방향과 거리를 정해 갈고리가 닿을 때 출발하고, 서버는 출발 표시를 기다린다 */
    void PrepareFly(const FROPActionProperty_WireFly& WireFly);

    /* 지금 자리에서 대상 앞까지 날아갈 포물선. 이미 그보다 가까우면 거리가 0이다 */
    FROPWireFlyPayload MakeFlyMove(const FROPActionProperty_WireFly& WireFly) const;

    /* Spot에 내려섰을 때 캡슐 중심의 높이를 찾는다. 대상의 발 높이(FeetZ) 근처에 걸을 수 있는 바닥이 없으면 false */
    bool FindLandingHeight(const FVector& Spot, double FeetZ, double& OutCenterZ) const;

    /* 원작처럼 처음 속도와 중력으로 포물선을 정한다. 대상이 높거나 낮으면 사이에 있는 턱을 넘을 만큼 더 높이 뜬다 (원작에 없음) */
    void SetFlyArc(const FROPActionProperty_WireFly& WireFly, FROPWireFlyPayload& InOutMove) const;

    /* 이 포물선을 따라가는 동안 벽이나 턱에 걸리지 않는지 */
    bool IsFlyPathClear(const FROPWireFlyPayload& Move) const;

    /* 날아가는 캡슐이 막히는 것만 찾는 검사. 다른 캐릭터는 통과한다. RadiusScale : 캡슐 반지름에 곱하는 값 */
    bool SweepFlyCapsule(const FVector& Start, const FVector& End, float RadiusScale, FHitResult& OutHit) const;

    /* 정해 둔 곳으로 출발한다 */
    UFUNCTION()
    void StartFly();

    /* 서버 : 클라이언트가 보낸 방향과 거리 / 출발 표시가 처음 실린 이동 */
    void HandleClientEvent(const FGameplayTag& EventTag, const FInstancedStruct& Payload);
    void OnServerFlyInputStarted();

    /* 날아가기에 쓰던 것을 모두 정리한다 (날아가는 중이면 멈춘다) */
    void ClearFly();

    UROPCharacterMovementComponent* GetROPMovement() const;

    /* 이 대상을 끌어올 수 있는지 : 끌려오는 몬스터이고, 죽었거나 다른 사람에게 끌려가는 중이 아니다 */
    static bool CanPullTarget(const AActor* Target);

    /* 서버 : 갈고리가 대상에 닿았다. 피해와 피격 리액션을 주고, 끌어올 수 있으면 끌어온다 */
    UFUNCTION()
    void OnWireArrived();

    /* 장착한 퍼펫 스트링 액터. 아직 복제되지 않았거나 다른 팔이면 nullptr */
    AROPLegionArm_PuppetString* GetPuppetStringArm() const;

    /* 줄을 쏠 방향 : 잠근 대상 -> 정면 AimAssistHalfAngle 안의 가장 가까운 적 -> 정면 */
    FVector ResolveWireDirection(const AROPLegionArm_PuppetString& Arm) const;

    /* 그 방향으로 쏜 줄이 닿는 곳을 구한다. 적에게 맞으면 OutHit을 채우고 true */
    bool TraceWire(const AROPLegionArm_PuppetString& Arm, const FVector& Direction, FVector& OutEndLocation, FROPHitResult& OutHit) const;

protected:
    /* 맞았을 때 쓰는 히트 데이터 행 (원작 와이어 액터의 Attached) */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString")
    FName WireHitRowName = TEXT("Hit_PC_Arm_WireAction_Attached");

    /* 서버 : 클라이언트가 보낸 도착점이 서버가 구한 도착점에서 이만큼(cm)보다 멀면 날아가기를 취소한다.
       지연 동안 대상이 움직인 만큼은 달라질 수 있다 */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0"))
    float ServerFlyTolerance = 300.f;

    /* 대상과의 높이 차이가 이보다 크면(cm) 턱을 넘을 만큼 더 높이 뜬다. 더 뜨는 높이의 한도(cm) */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0"))
    float ArcRaiseMinEndHeight = 45.f;

    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0"))
    float MaxArcRaise = 300.f;

    /* 잠근 대상이 없을 때 정면에서 이 각도(도) 안의 적을 겨눈다 (원작 조준 보정 20) */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0", ClampMax = "90"))
    float AimAssistHalfAngle = 20.f;

    /* 줄의 판정 반지름 (cm). 원작 값을 몰라 정한 값 */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0"))
    float WireRadius = 15.f;

private:
    /* 서버 : 이번에 쏜 줄이 맞았는지 */
    bool bWireHit = false;

    /* 이번에 쏜 줄에 맞은 정보. 서버는 갈고리가 닿을 때 피해에 쓰고, 두 머신 모두 날아갈 대상을 여기서 찾는다 */
    FROPHitResult PendingWireHit;

    /* 갈고리가 닿는 시각 (이 머신의 월드 시각) */
    double WireArriveTime = 0.0;

    /* 날아갈 방향, 거리, 도착 높이. 서버는 클라이언트가 보낸 값을 받기 전까지 비어 있다 */
    FROPWireFlyPayload FlyMove;
    bool bHasFlyMove = false;

    /* 날아가는 동작 동안 걷지 못하게 붙인 State.Movement.Immobile을 떼야 하는지 */
    bool bAddedFlyImmobileTag = false;

    FDelegateHandle ServerFlyInputHandle;

    UPROPERTY(Transient)
    TObjectPtr<UAbilityTask_WaitDelay> FlyDelayTask;

    UPROPERTY(Transient)
    TObjectPtr<UROPAbilityTask_WireFly> FlyTask;
};
