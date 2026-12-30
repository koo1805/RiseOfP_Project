// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <Character/Defines/ROPCharacterStructs.h>
#include "ROPMoveMontageComponent.generated.h"

class UAnimInstance;
class UCharacterMovementComponent;

/** 지금 재생 중인 이동 계열 몽타주 종류 (서버 전용, 복제 안 함) */
enum class EROPLocomotionMontageType : uint8
{
    None,
    Move,   /* 이동 (루트 모션, 회전에 영향 없음) */
    Turn,   /* 제자리 턴 (재생 동안 회전 속도 변경) */
};

/**
 * 이동 몽타주 컴포넌트 (몽타주 루트 모션으로 이동하는 AI 캐릭터에 붙인다)
 *
 * 몬스터·보스는 이동도 루트 모션 몽타주(MoveSlot, 반복 섹션)로 한다. 서버의 BT 이동 태스크가 이 컴포넌트로
 * 이동 몽타주를 재생·정지하면, 복제 정보를 받은 클라이언트가 같은 몽타주를 재생·정지한다.
 *  - ACharacter::PlayAnimMontage는 복제되지 않고, 루트 모션 복제(ACharacter::OnRep_RootMotion)는 클라이언트에서
 *    같은 몽타주가 이미 재생 중일 때 위치만 맞춘다 -> 몽타주 재생 자체를 복제해야 한다.
 *  - 공격·스킬 몽타주는 어빌리티(GAS)가 복제하므로 여기서 다루지 않는다.
 *  - 서버에서 다른 몽타주가 이동 몽타주를 덮어쓰면(끊김) 복제 정보를 비우고, 재생할 때 넘긴 콜백을 부른다.
 * 흐름은 UAbilityTask_PlayMontageAndWait를 따랐다(끊김 감지, 스스로 멈출 때 델리게이트 먼저 해제).
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPMoveMontageComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPMoveMontageComponent();

#pragma region[Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
#pragma endregion

#pragma region[Member Functions]
public:
    /** 서버에서 이동 배율을 변경한다. 이동 중이면 즉시 적용하며 제자리 턴에는 적용하지 않는다. */
    bool SetMoveSpeedRate(float InRate);
    float GetMoveSpeedRate() const { return MoveSpeedRate; }

    /**
     * 이동 몽타주 재생 (서버). 같은 몽타주가 이미 재생 중이면 재생 속도만 바꾼다.
     * OnInterrupted = 다른 몽타주가 덮어써 끊겼을 때 서버에서 한 번 불린다 (StopMoveMontage로 멈출 때는 안 불림).
     * 반환: 재생(또는 이미 재생 중)이면 true.
     */
    bool PlayMoveMontage(UAnimMontage* Montage, float PlayRate, float StopBlendOutTime, FSimpleDelegate OnInterrupted = FSimpleDelegate());

    /**
     * 제자리 턴 몽타주 재생 (서버). 회전은 모션 워핑이 한다: 턴 몽타주의 모션 워핑 노티파이 구간(회전만, Facing)이
     * WarpTargetName 대상 쪽으로 몸을 돌린다 (원작 턴 애니는 회전이 없지만 워핑 Slerp 방식은 구간 동안 회전을 더함).
     * 에셋 설정: Scripts/setup_turn_montage_warp.py (애니 루트 모션 켜기 + 노티파이 추가).
     * TargetActor가 있으면 그 액터를 따라가는 워핑 대상, 없으면 TargetLocation 고정 대상. 턴이 끝나면 워핑 대상을 지운다.
     */
    bool PlayTurnMontage(UAnimMontage* Montage, FName WarpTargetName, const AActor* TargetActor, const FVector& TargetLocation,
        float PlayRate, float StopBlendOutTime, FSimpleDelegate OnInterrupted = FSimpleDelegate());

    /* 이동 몽타주 정지 (서버). 이동 몽타주가 재생 중일 때만, Montage를 지정하면 그 몽타주일 때만 멈춘다. 회전에는 영향 없음 */
    void StopMoveMontage(const UAnimMontage* Montage = nullptr);

    /* 턴 몽타주 정지 (서버). 턴 몽타주가 재생 중일 때만, Montage를 지정하면 그 몽타주일 때만 멈추고 워핑 대상을 지운다 */
    void StopTurnMontage(const UAnimMontage* Montage = nullptr);

    /* 이동 몽타주가 실제로 재생 중인지 (Montage를 지정하면 그 몽타주일 때만 true) */
    bool IsMoveMontagePlaying(const UAnimMontage* Montage = nullptr) const;

    /* 턴 몽타주가 실제로 재생 중인지 (Montage를 지정하면 그 몽타주일 때만 true) */
    bool IsTurnMontagePlaying(const UAnimMontage* Montage = nullptr) const;

    /* 서버: 마지막 턴이 끝난 뒤 지난 시간(초). 턴 중이면 0, 한 번도 안 돌았으면 아주 큰 값 (회전 쿨타임 판정용) */
    float GetTimeSinceLastTurn() const;

private:
    UFUNCTION()
    void OnRep_MoveMontageInfo(const FROPMoveMontageRepInfo& OldInfo);

private:
    /* 서버: 이동·턴 공용 재생. 다른 몽타주나 다른 종류가 재생 중이면 먼저 멈춘다 */
    bool PlayLocomotionMontage(UAnimMontage* Montage, float PlayRate, float StopBlendOutTime, FSimpleDelegate OnInterrupted, EROPLocomotionMontageType Type);

    /* 서버: 지금 몽타주를 멈추고 정보를 비운다 (턴이었으면 워핑 대상을 지움) */
    void StopCurrentLocomotionMontage();

    /* 서버: Type 몽타주가 실제로 재생 중인지 */
    bool IsLocomotionMontagePlaying(const UAnimMontage* Montage, EROPLocomotionMontageType Type) const;

    /* 이 머신에 Info 적용 (재생 / 속도 변경). 서버·클라이언트 공용 */
    bool ApplyMoveMontage(const FROPMoveMontageRepInfo& Info);

    /* 이 머신에서 Montage를 멈춘다 (재생 중일 때만, 끊김 델리게이트를 먼저 해제) */
    void StopMoveMontageLocal(const UAnimMontage* Montage, float BlendOutTime);

    /* 서버: 이동 몽타주 블렌드 아웃 시작 (끊김 또는 끝남) */
    void OnMoveMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted);

    /* 서버: 턴이 끝났을 때 정리 (워핑 대상 제거) */
    void OnTurnEnded();

private:
    UAnimInstance* GetAnimInstance() const;
    class UMotionWarpingComponent* GetMotionWarpingComponent() const;
    bool HasAuthority() const;
#pragma endregion

private:
    /* 이동 몽타주 복제 정보 */
    UPROPERTY(ReplicatedUsing = OnRep_MoveMontageInfo)
    FROPMoveMontageRepInfo MoveMontageInfo;

    /* 서버에서 다음 배율 변경까지 유지한다. 클라이언트에는 최종 PlayRate만 복제한다. */
    float MoveSpeedRate = 1.f;

    /* 현재 이동 태스크가 지정한 배율 적용 전 재생속도 */
    float BaseMovePlayRate = 1.f;

    /* 서버: 지금 재생 중인 몽타주 종류 */
    EROPLocomotionMontageType CurrentType = EROPLocomotionMontageType::None;

    /* 서버: 이동 몽타주가 끊겼을 때 알릴 곳 */
    FSimpleDelegate InterruptedDelegate;

    /* 서버: 턴 몽타주가 쓰는 워핑 대상 이름 (턴이 끝나면 지움) */
    FName TurnWarpTargetName = NAME_None;

    /* 서버: 마지막 턴이 끝난 월드 시각 (음수 = 아직 안 돔) */
    double LastTurnEndTime = -1.0;
};
