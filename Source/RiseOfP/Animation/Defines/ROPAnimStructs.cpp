// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimStructs.h"
#include <GameFramework/Character.h>
#include <Character/Components/ROPCharacterMovementComponent.h>

FROPAnimInstanceProxy::FROPAnimInstanceProxy(UAnimInstance* InAnimInstance)
    : FAnimInstanceProxy(InAnimInstance)
{

}

void FROPAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
    FAnimInstanceProxy::Initialize(InAnimInstance);

    check(IsInGameThread());
    check(InAnimInstance);

    //OwnerCharacter, OwnerMovementComponent 캐싱
    if (ACharacter* OwnerCharacter = Cast<ACharacter>(InAnimInstance->TryGetPawnOwner()))
    {
        CachedOwnerCharacter = OwnerCharacter;
        CachedOwnerMovementComponent = OwnerCharacter->GetCharacterMovement<UROPCharacterMovementComponent>();

        UpdateOwnerInfo();
    }
}

void FROPAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
    FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);

    UpdateOwnerInfo();
}

void FROPAnimInstanceProxy::UpdateOwnerInfo()
{
    //여기서는 Owner Character와 MovementComponent로부터 값의 복사만 이루어진다.
    //상세 계산은 이후 NativeThreadSafeUpdateAnimation, 애니메이션 스레드에서 진행
    //반드시 게임스레드에서만 실행되어야 함
    check(IsInGameThread());

    //Owner로부터의 이동 및 회전 주요값들 복사
    ACharacter* OwnerCharacter = CachedOwnerCharacter.Get();
    UROPCharacterMovementComponent* OwnerMovementComponent = CachedOwnerMovementComponent.Get();

    IsValidOwner = OwnerCharacter && OwnerMovementComponent;
    if (IsValidOwner)
    {
        Velocity = OwnerCharacter->GetVelocity();
        Rotation = OwnerCharacter->GetActorRotation();
        Acceleration = OwnerMovementComponent->GetCurrentAcceleration();
        bIsPlayingRootMotion = OwnerCharacter->IsPlayingRootMotion();
        bIsFalling = OwnerMovementComponent->IsFalling();
        MovementStateFlag = OwnerMovementComponent->GetMovementStateFlags();
    }
    else
    {
        Velocity = FVector::ZeroVector;
        Rotation = FRotator::ZeroRotator;
        Acceleration = FVector::ZeroVector;
        bIsPlayingRootMotion = false;
        bIsFalling = false;
        MovementStateFlag = EROPMovementStateFlags::None;
    }
}