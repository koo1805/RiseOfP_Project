// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPActionCamera.h"
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Camera/CameraComponent.h>
#include <Character/Components/ROPSpringArmComponent.h>
#include <Engine/World.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GameFramework/Character.h>
#include <GameFramework/PlayerController.h>
#include <GlobalDefines/ROPGameplayTags.h>

AROPActionCamera::AROPActionCamera()
{
    CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
    RootComponent = CameraComponent;

    /* 캐릭터와 대상이 움직인 다음에 따라간다 */
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;

    bReplicates = false;

    CancelTags.AddTag(ROPGameplayTags::State_UseAbility_Dodge);
    CancelTags.AddTag(ROPGameplayTags::State_Reaction);
    CancelTags.AddTag(ROPGameplayTags::State_Downed);
    CancelTags.AddTag(ROPGameplayTags::State_Dead);
}

bool AROPActionCamera::InitializeCamera(ACharacter* Character, AActor* Target, const FMinimalViewInfo& StartView)
{
    OwnerCharacter = Character;
    TargetActor = Target;
    OwnerController = Character->GetController<APlayerController>();

    if (const UCameraComponent* DefaultCamera = Character->FindComponentByClass<UCameraComponent>())
    {
        BaseFOV = DefaultCamera->FieldOfView;
    }

    return OnStartCamera(StartView);
}

void AROPActionCamera::BeginPlay()
{
    Super::BeginPlay();

    /* 첫 프레임부터 연출 위치에서 섞이기 시작하게 한다 */
    if (OwnerCharacter.IsValid())
    {
        UpdateCamera();
    }
}

void AROPActionCamera::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    /* 캐릭터가 사라지면 뷰 타깃은 엔진이 컨트롤러 쪽으로 되돌린다 */
    if (!OwnerCharacter.IsValid() || !OwnerController.IsValid())
    {
        Destroy();
        return;
    }

    CameraTime += DeltaSeconds;

    /* 돌아가는 동안에도 계속 움직여야 두 카메라가 매끄럽게 섞인다 */
    UpdateCamera();

    /* 평소 카메라의 좌우를 연출 카메라에 미리 맞춰 둔다. 돌아갈 때 맞추면 스프링 암의 회전 지연 때문에 화면이 옆으로 흔들린다.
       위아래는 켜기 전 그대로 둔다. 대상이 발 앞에 있으면 연출이 끝난 뒤에도 바닥을 내려다보게 된다 (원작은 위아래도 맞춘다) */
    if (!bStopping && CameraTime >= BlendIn.BlendTime)
    {
        OwnerController->SetControlRotation(FRotator(OwnerController->GetControlRotation().Pitch, GetActorRotation().Yaw, 0.f));
    }

    if (CameraTime >= Duration || ShouldCancel())
    {
        Stop();
    }
}

void AROPActionCamera::Stop()
{
    if (bStopping)
    {
        return;
    }

    if (OwnerController.IsValid() && OwnerCharacter.IsValid() && OwnerController->GetViewTarget() == this)
    {
        OwnerController->SetViewTarget(OwnerCharacter.Get(), BlendOut);
    }

    FinishAfter(BlendOut.BlendTime);
}

void AROPActionCamera::FinishAfter(float BlendTime)
{
    bStopping = true;
    SetLifeSpan(BlendTime + 0.1f);
}

bool AROPActionCamera::OnStartCamera(const FMinimalViewInfo& StartView)
{
    return true;
}

FRotator AROPActionCamera::CalculateRotation() const
{
    return GetActorRotation();
}

bool AROPActionCamera::ShouldCancel() const
{
    const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(OwnerCharacter.Get());
    return ASC && ASC->HasAnyMatchingGameplayTags(CancelTags);
}

void AROPActionCamera::UpdateCamera()
{
    const FRotator CameraRotation = CalculateRotation();

    /* 평소 카메라와 같은 점(스프링 암의 시작점)을 중심으로 돈다 */
    const UROPSpringArmComponent* SpringArm = UROPGameplayFunctionLibrary::GetSpringArmComponent(OwnerCharacter.Get());
    const FVector PivotLocation = SpringArm ? SpringArm->GetComponentLocation() : OwnerCharacter->GetActorLocation();
    const FVector CameraLocation = PivotLocation - CameraRotation.Vector() * CameraDistance + CameraRotation.RotateVector(CalculateOffset());

    SetActorLocationAndRotation(ResolveObstruction(CameraLocation), CameraRotation);
    CameraComponent->SetFieldOfView(BaseFOV + CalculateFOVOffset());
}

FVector AROPActionCamera::ResolveObstruction(const FVector& CameraLocation) const
{
    FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(ROPActionCamera), false, OwnerCharacter.Get());
    QueryParams.AddIgnoredActor(TargetActor.Get());

    FHitResult Hit;
    const bool bBlocked = GetWorld()->SweepSingleByChannel(Hit, OwnerCharacter->GetActorLocation(), CameraLocation, FQuat::Identity,
        ECC_Camera, FCollisionShape::MakeSphere(5.f), QueryParams);

    return bBlocked ? Hit.Location : CameraLocation;
}
