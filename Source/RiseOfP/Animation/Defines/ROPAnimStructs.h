// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimInstanceProxy.h>
#include <Character/Defines/ROPCharacterEnums.h>
#include "ROPAnimStructs.generated.h"

class ACharacter;
class UROPCharacterMovementComponent;

USTRUCT()
struct FROPAnimInstanceProxy : public FAnimInstanceProxy
{
    GENERATED_BODY()

    friend class UROPAnimInstance;

public:
    FROPAnimInstanceProxy() = default;
    explicit FROPAnimInstanceProxy(UAnimInstance* InAnimInstance);

    FROPAnimInstanceProxy(const FROPAnimInstanceProxy&) = default;
    FROPAnimInstanceProxy& operator=(const FROPAnimInstanceProxy&) = default;
    FROPAnimInstanceProxy& operator=(FROPAnimInstanceProxy&&) = default;

    virtual ~FROPAnimInstanceProxy() override = default;

protected:
    //처음 초기화 시 호출
    virtual void Initialize(UAnimInstance* InAnimInstance) override;

    //매 애니메이션 프레임마다 호출(GameThread에서만 호출)
    virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;

    //ABP 그래프가 만든 최종 자세에 몸 올림(BodyRaiseHeight)을 더한다 (애니메이션 스레드)
    virtual bool Evaluate_WithRoot(FPoseContext& Output, FAnimNode_Base* InRootNode) override;

private:
    void UpdateOwnerInfo();

private:
    /* 현재 Owner의 유효 여부 */
    bool IsValidOwner = false;

    /* Owner의 Velocity */
    FVector Velocity = FVector::ZeroVector;

    /* Owner의 회전방향 */
    FRotator Rotation = FRotator::ZeroRotator;

    /* Owner의 가속정보 */
    FVector Acceleration = FVector::ZeroVector;

    /* Owner의 루트모션 재생 여부 */
    bool bIsPlayingRootMotion = false;

    /* Owner가 공중(낙하 이동 모드)인지 여부 */
    bool bIsFalling = false;

    /* 이동 상태 플래그(Sprinting, Guarding, Focus 등 실제 상태) */
    EROPMovementStateFlags MovementStateFlag = EROPMovementStateFlags::None;

    /* Root 본을 위로 올릴 높이 (메시 공간, cm). UROPAnimInstance가 계산, 0 = 그대로 */
    float BodyRaiseHeight = 0.f;

    //Owner 캐릭터 및 MovementComponent에 대한 캐싱된 약 포인터
    //절대로 애니메이션 스레드에서 이 객체에 직접 접근하지 말것
private:
    TWeakObjectPtr<ACharacter> CachedOwnerCharacter = nullptr;
    TWeakObjectPtr<UROPCharacterMovementComponent> CachedOwnerMovementComponent = nullptr;
};