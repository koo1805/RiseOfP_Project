// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimInstance.h>
#include <Animation/Defines/ROPAnimEnums.h>
#include "ROPAnimInstance.generated.h"

class ACharacter;
class UAnimSequenceBase;
struct FROPAnimInstanceProxy;

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPAnimInstance : public UAnimInstance
{
	GENERATED_BODY()
	
private:
    /* 이동상태 관련 플래그들로부터 State 결정 */
    static EROPLocomotionState ResolveLocomotionState(const FROPAnimInstanceProxy& AnimInstanceProxy, bool IsMoving);

public:
    virtual void NativeThreadSafeUpdateAnimation(float DeltaSeconds) override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
    virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
    virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* InProxy) override;

public:
    /* 피격 강직 재생: 방향(X 좌우, Y 앞뒤, BS_Endure 축)을 넣고 FlipFlop을 뒤집어 상태를 다시 시작한다 */
    UFUNCTION(BlueprintCallable, Category = "AnimData|Functioin")
    void PlayHitAdditive(FVector2D Direction, float PlayRate = 1.f);

    /* 몸 전체를 올릴 높이 (메시 공간, cm) */
    float GetBodyRaiseHeight() const { return BodyRaiseHeight; }

private:
    /* 한 발: 트레이스 → 목표 높이(메시 원점 대비) / 바닥 회전 */
    bool TraceFoot(FName Bone, const FVector& MeshOrigin, float& OutHeight, FRotator& OutRotation, float& OutPlantWeight) const;

    /* 보이는 바닥이 캡슐 바닥보다 높은 곳(LIKOnly 지면)에서 몸 전체를 올린다 (플레이어, 몬스터 공용). 게임 스레드 */
    void UpdateBodyRaise(float DeltaSeconds);

    /* 공격 높이 보정 (시험): 공격 몽타주 동안 대상 높이에 맞춰 상체(LookAt UpperBody)를 숙인다. 게임 스레드 */
    void UpdateAttackHeightAdjust(float DeltaSeconds);

    /* 지금 재생 중인 몽타주가 판정 노티파이를 가진 공격 몽타주인지 (블렌드 아웃 중이면 아님) */
    bool IsPlayingAttackMontage();

private:
    /* 현재 이동 입력 여부 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    bool bHasAcceleration = false;

    /* 현재 지면위에서의 이동속도 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float GroundSpeed = 0.f;

    /* Target Focus 상태에서의 Forward 이동속도 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float ForwardSpeed = 0.f;

    /* Target Focus 상태에서의 Right 이동속도 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float RightSpeed = 0.f;

    /* Target Focus 상태에서의 방향 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float MoveDirection = 0.f;

    /* 현재 Locomotion State */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    EROPLocomotionState LocomotionState = EROPLocomotionState::Idle;

    /* 원작 Cached_IsGuarding: 가드 중이면 하체 몽타주를 Root부터 섞는다. LocomotionState == GuardMove에서 계산 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    bool bIsGuarding = false;

    /* 원작 Cached_UseFullBody: 몽타주(DefaultSlot)를 전신으로 쓸지(false면 상체만, 하체는 상태 머신) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    bool bUseFullBody = true;

    /* LookAtType: 0·1 = 없음, 2 = 머리(Head), 3 = 상체(Spine) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    int32 LookAtType = 0;

    /* LookAtHead.LookAtRotation / LookAtUpperBody.LookAtRotation (가산 회전) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    FRotator LookAtHeadRotation = FRotator::ZeroRotator;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    FRotator LookAtUpperBodyRotation = FRotator::ZeroRotator;

    /* LookAtHead.LookAtLocation (머리 LookAt 노드 목표, 컴포넌트 공간; 알레키노 ABP) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    FVector LookAtHeadLocation = FVector(0.f, 0.f, 100.f);

    /* 원작 MainFSMData.RagdollFreeze_Enable: 켜지면 포즈 스냅숏 "DiePose"로 고정 (SavePoseSnapshot은 게임 코드) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    bool bRagdollFreeze = false;

    /* 원작 HitAdditiveDirection / AdditivePlayRate / MainFSMData.bAdditiveHitFlipFlop (피격 강직 BS_Endure) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    FVector2D HitAdditiveDirection = FVector2D::ZeroVector;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float AdditivePlayRate = 1.f;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    bool bAdditiveHitFlipFlop = false;

    /* 피격 강직이 한 번이라도 재생됐는지(기본 상태 ADD_Pino_Endure_N에서 빠져나오는 조건) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    bool bHasAdditiveHit = false;

    /* 원작 Cached_SlaveArm_Additive_Anim / _Alpha: 왼팔(리전 암) 애디티브 */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    TObjectPtr<UAnimSequenceBase> SlaveArmAdditiveAnim = nullptr;

    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float SlaveArmAdditiveAlpha = 0.f;

    /* 원작 Cinematic_IK_Alpha: 발 IK 세기(컷신 등에서 0) */
    UPROPERTY(VisibleDefaultsOnly, BlueprintReadOnly, Category = "AnimData|LocomotionData", meta = (AllowPrivateAccess = "true"))
    float FootIKAlpha = 1.f;

private:
    /*
     * 발 IK(원작 방식: 원작 C++ 부모가 계산하던 IK_PelvisOffset / IK_LocationOffsetInverseZ_L·R / IK_RotationOffset_L·R).
     * 양발 아래를 트레이스해 바닥 높이 차이만큼 발을 올리고(발 본 공간 오프셋), 낮은 발에 맞춰 골반을 내리며,
     * 바닥 기울기에 맞춰 발을 돌린다(월드 공간 가산 회전). 값은 보간된다.
     */
    UPROPERTY(BlueprintReadOnly, Category = "AnimData|FootIK", meta = (AllowPrivateAccess = "true"))
    FVector IKPelvisOffset = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "AnimData|FootIK", meta = (AllowPrivateAccess = "true"))
    FVector IKFootOffsetL = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "AnimData|FootIK", meta = (AllowPrivateAccess = "true"))
    FVector IKFootOffsetR = FVector::ZeroVector;

    UPROPERTY(BlueprintReadOnly, Category = "AnimData|FootIK", meta = (AllowPrivateAccess = "true"))
    FRotator IKFootRotationL = FRotator::ZeroRotator;

    UPROPERTY(BlueprintReadOnly, Category = "AnimData|FootIK", meta = (AllowPrivateAccess = "true"))
    FRotator IKFootRotationR = FRotator::ZeroRotator;

private:
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    FName IKFootBoneL = TEXT("Bip001-L-Foot");

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    FName IKFootBoneR = TEXT("Bip001-R-Foot");

    /* 메시 원점 기준 트레이스 시작 높이 / 아래로 내려갈 거리(cm) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKTraceUp = 50.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKTraceDown = 60.f;

    /* 발이 애니메이션 높이에서 벗어날 수 있는 최대 거리 / 골반 최대 내림(cm) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKMaxFootOffset = 45.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKMaxPelvisOffset = 40.f;

    /* 보간 속도(FInterpTo) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKInterpSpeed = 10.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKRotationInterpSpeed = 6.f;

    /* 구 스윕 반경(cm): 발 밑 면적에서 가장 높은 접점을 잡아 계단 모서리에서 높이가 번갈아 바뀌지 않게 */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKTraceRadius = 6.f;

    /* 발이 들린 동안은 오프셋을 줄인다: 발 - 바닥 거리에서 발목 높이를 뺀 값이 0 → 전부 적용, IKSwingFadeHeight 이상 → 0 */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKAnkleHeight = 10.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKSwingFadeHeight = 20.f;

    /* 이보다 기운 바닥(계단 모서리·옆면)은 발을 돌리지 않는다(도) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    float IKMaxFootSlope = 35.f;

    /* 트레이스 채널(LIK = GameTraceChannel1) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|FootIK")
    TEnumAsByte<ECollisionChannel> IKTraceChannel = ECC_GameTraceChannel1;

    /* Foot IK 디버깅 표시 플래그 */
    UPROPERTY(EditAnywhere, Category = "AnimData|FootIK")
    bool bDrawFootIKDebug = false;

private:
    /*
     * 보간 중인 현재 값(프레임 간 유지 - 지역변수로 바꾸면 안 됨). 
     * NativeUpdateAnimation에서 FInterpTo로 목표에 다가간다.
     * 단위 cm, 메시 원점(애니메이션 발바닥 평면) 기준 월드 Z 차이.
     */

    /* 왼발·오른발 아래 바닥 높이(+ 위, − 아래, ±IKMaxFootOffset). 들린 발은 0 쪽으로 줄어든 값 */
    float FootHeightL = 0.f;
    float FootHeightR = 0.f;

    /* 골반 내림량(0 ~ −IKMaxPelvisOffset): 낮은 쪽 발까지만 내림. IKPelvisOffset.Z와 같고, 발 오프셋 = 발 높이 − 이 값 */
    float PelvisHeight = 0.f;

    /* 몸 올림 (0 이상). 프록시가 복사해 최종 자세의 Root 본에 더한다 */
    float BodyRaiseHeight = 0.f;

private:
    /*
     * 공격 높이 보정 (시험, 원작에 없는 계산 - 원작 ABP의 LookAtUpperBody 노드를 빌려 씀)
     * 척추 기준점에서 대상 조준점을 보는 각도와, 기준 조준 높이를 보는 각도의 차이만큼 Spine을 Pitch로 돌린다.
     * 각 머신이 자기 월드의 대상 위치로 계산 (복제 없음)
     */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    bool bEnableAttackHeightAdjust = false;

    /* 회전 기준점 높이 (메시 원점 = 발바닥 기준, cm) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightPivotHeight = 100.f;

    /* 보정이 0이 되는 대상 조준점 높이 (발 기준, cm) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightReferenceAimHeight = 120.f;

    /* 각도 계산에 쓰는 수평 거리 범위 (cm). 최대보다 멀면 보정 안 함 */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightMinDistance = 100.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightMaxDistance = 400.f;

    /* 숙이는 최대 각도 / 드는 최대 각도 (도) */
    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightMaxDownAngle = 25.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightMaxUpAngle = 0.f;

    UPROPERTY(EditDefaultsOnly, Category = "AnimData|AttackHeight")
    float AttackHeightInterpSpeed = 10.f;

    /* 현재 보정 각도 (보간 중, 음수 = 숙임) */
    float AttackHeightPitch = 0.f;

    /* 몽타주별 '판정 노티파이 있음' 캐시 */
    TMap<TWeakObjectPtr<const UAnimMontage>, bool> AttackMontageCache;
};
