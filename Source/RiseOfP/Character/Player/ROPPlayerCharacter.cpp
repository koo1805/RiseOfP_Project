// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerCharacter.h"
#include <GlobalDefines/ROPLogDefines.h>
#include <Components/CapsuleComponent.h>
#include <GameFramework/SpringArmComponent.h>
#include <Camera/CameraComponent.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <Character/Components/ROPTargetLockComponent.h>
#include <GameFramework/PlayerState.h>
#include <AbilitySystemComponent.h>
#include <GlobalDefines/ROPGlobalEnums.h>


AROPPlayerCharacter::AROPPlayerCharacter(const FObjectInitializer& ObjectInitializer)
    :AROPCharacterBase(ObjectInitializer)
{
    /* 스프링 암 컴포넌트 생성 및 설정 */
    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    check(nullptr != CameraBoom);
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 500.0f;
    CameraBoom->bUsePawnControlRotation = true;// 컨트롤러의 회전을 따라가도록 설정
    CameraBoom->bEnableCameraLag = true; // 카메라 지연 활성화
    CameraBoom->bEnableCameraRotationLag = true; // 카메라 회전 지연 활성화
    CameraBoom->CameraLagSpeed = 3.f;
    CameraBoom->CameraLagMaxDistance = 100.f;
    CameraBoom->SetRelativeLocation(FVector(0.f, 0.f, 75.f));

    /* 카메라 컴포넌트 생성 및 설정 */
    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    check(nullptr != FollowCamera);
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->FieldOfView = 60.f;
    FollowCamera->bUsePawnControlRotation = false; // 카메라는 캐릭터 회전에 따라 회전하지 않음

    /* 타겟잠금 컴포넌트 (대상 찾기·전환·서버 전달) */
    TargetLockComponent = CreateDefaultSubobject<UROPTargetLockComponent>(TEXT("TargetLockComponent"));
    check(nullptr != TargetLockComponent);

    /* 충돌체 초기 설정 */
    UCapsuleComponent* CapsuleComp = GetCapsuleComponent();
    check(nullptr != CapsuleComp);
    CapsuleComp->InitCapsuleSize(56.f, 97.0f);

    /* 이동 컴포넌트 초기 설정 */
    UROPCharacterMovementComponent* CharacterMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>();
    check(nullptr != CharacterMovementComponent);

    /* 이동 방향에 대한 회전 설정 */
    CharacterMovementComponent->bOrientRotationToMovement = true;
    CharacterMovementComponent->RotationRate = FRotator(0.0f, 580.0f, 0.0f);

    /* 이동컴포넌트 속성 값 */
    CharacterMovementComponent->GravityScale = 1.6f;
    CharacterMovementComponent->MaxStepHeight = 40.f;
    CharacterMovementComponent->JumpZVelocity = 50.f;
    CharacterMovementComponent->MaxWalkSpeed = 400.f;
    CharacterMovementComponent->SetWalkableFloorAngle(40.f);
    //CharacterMovementComponent->SetWalkableFloorZ(0.76604444f);
    CharacterMovementComponent->BrakingFrictionFactor = 1.f;
    CharacterMovementComponent->AirControl = 1.f;
    CharacterMovementComponent->AirControlBoostMultiplier = 0.f;
    CharacterMovementComponent->AirControlBoostVelocityThreshold = 0.f;
    CharacterMovementComponent->FallingLateralFriction = 0.5f;
    CharacterMovementComponent->PerchRadiusThreshold = 36.f;
    CharacterMovementComponent->PerchAdditionalHeight = 20.f;
    CharacterMovementComponent->LedgeCheckThreshold = 50.f;

    /*CharacterMovementComponent->MinAnalogWalkSpeed = 20.f;
    CharacterMovementComponent->BrakingDecelerationWalking = 2000.f;
    CharacterMovementComponent->BrakingDecelerationFalling = 1500.0f;*/

    // 컨트롤러 회전 사용 여부 설정
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    SetGenericTeamId(static_cast<uint8>(TeamId::Player));
}

UAbilitySystemComponent* AROPPlayerCharacter::GetAbilitySystemComponent() const
{
    return CachedAbilitySystemComponent.Get();
}

#pragma region[Parent Functions Override]
void AROPPlayerCharacter::OnPlayerStateChanged(APlayerState* NewPlayerState, APlayerState* OldPlayerState)
{
    if (NewPlayerState)
    {
        /* 특정 PlayerState가 설정되었을 때(Possess 등) */
        OnSetPlayerState();
    }
    else
    {
        /* PlayerState가 리셋되었을 때(Unpossess 등) */
        OnResetPlayerState();
    }
}

void AROPPlayerCharacter::OnSetPlayerState_Implementation()
{
    IAbilitySystemInterface* OwnerAbilitySystemInterface = Cast<IAbilitySystemInterface>(GetPlayerState());
    UAbilitySystemComponent* OwnerASC = OwnerAbilitySystemInterface ? OwnerAbilitySystemInterface->GetAbilitySystemComponent() : nullptr;
    checkf(OwnerASC, TEXT("[%s], Invalid OwnerASC"), LOG_CALLINFO);

    CachedAbilitySystemComponent = OwnerASC;

    /* 이동 컴포넌트가 ASC의 이동 관련 태그 변화를 받도록 연결 */
    if (UROPCharacterMovementComponent* ROPMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>())
    {
        ROPMovementComponent->BindAbilitySystem(OwnerASC);
    }
}

void AROPPlayerCharacter::OnResetPlayerState_Implementation()
{
    if (UROPCharacterMovementComponent* ROPMovementComponent = GetCharacterMovement<UROPCharacterMovementComponent>())
    {
        ROPMovementComponent->UnbindAbilitySystem();
    }

    CachedAbilitySystemComponent.Reset();
}
#pragma endregion
