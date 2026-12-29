// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPLegionArm_PuppetString.h"
#include <CableComponent.h>
#include <Camera/ROPActionCamera.h>
#include <Camera/ROPPlayerCameraManager.h>
#include <Character/Components/ROPCharacterMovementComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/StaticMeshComponent.h>
#include <GameFramework/Character.h>
#include <GameFramework/GameStateBase.h>
#include <Kismet/GameplayStatics.h>
#include <Net/UnrealNetwork.h>
#include <PhysicalMaterials/PhysicalMaterial.h>
#include <Sound/SoundBase.h>

AROPLegionArm_PuppetString::AROPLegionArm_PuppetString()
{
    HookMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HookMeshComponent"));
    HookMeshComponent->SetupAttachment(ArmMeshComponent);
    HookMeshComponent->SetUsingAbsoluteLocation(true);
    HookMeshComponent->SetUsingAbsoluteRotation(true);
    HookMeshComponent->SetUsingAbsoluteScale(true);
    HookMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    HookMeshComponent->SetGenerateOverlapEvents(false);
    HookMeshComponent->SetCanEverAffectNavigation(false);
    HookMeshComponent->SetVisibility(false);

    WireCableComponent = CreateDefaultSubobject<UCableComponent>(TEXT("WireCableComponent"));
    WireCableComponent->SetupAttachment(ArmMeshComponent, TEXT("FX_Muzzle_03"));
    /* 줄 끝을 갈고리에 붙이는 것은 PlayWire에서 한다. 생성자에서 지정하면 원본(CDO)의 갈고리를 가리켜 끝이 월드 원점에 붙는다 */
    WireCableComponent->EndLocation = FVector::ZeroVector;
    /* 원작 BP_Wire_GrappleGun_Base의 Cable 값. SolverIterations만 다르다 (원작 3은 갈고리가 빨리 들어올 때 줄이 꺾인다) */
    WireCableComponent->NumSegments = 25;
    WireCableComponent->SubstepTime = 0.01f;
    WireCableComponent->SolverIterations = 12;
    WireCableComponent->bEnableStiffness = true;
    WireCableComponent->CableWidth = 3.5f;
    WireCableComponent->NumSides = 8;
    WireCableComponent->SetCanEverAffectNavigation(false);
    WireCableComponent->SetVisibility(false);
    WireCableComponent->PrimaryComponentTick.bStartWithTickEnabled = false;

    /* 원작 RopeTimeLine의 키와 접선 : (0, 0) -> (1, 1) */
    FRichCurve* HookCurve = RewindHookCurve.GetRichCurve();
    const FKeyHandle StartKey = HookCurve->AddKey(0.f, 0.f);
    const FKeyHandle EndKey = HookCurve->AddKey(1.f, 1.f);
    HookCurve->SetKeyInterpMode(StartKey, RCIM_Cubic);
    HookCurve->SetKeyInterpMode(EndKey, RCIM_Cubic);
    HookCurve->SetKeyTangentMode(StartKey, RCTM_Break);
    HookCurve->SetKeyTangentMode(EndKey, RCTM_Break);
    HookCurve->GetKey(StartKey).LeaveTangent = 0.209f;
    HookCurve->GetKey(EndKey).ArriveTangent = 2.47f;

    /* 줄이 나가 있는 동안만 켠다. 팔 자세가 정해진 뒤에 갈고리를 옮긴다 */
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void AROPLegionArm_PuppetString::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    /* 쏜 본인은 어빌리티가 이미 자기 화면에 쐈다 */
    DOREPLIFETIME_CONDITION(AROPLegionArm_PuppetString, WireShot, COND_SkipOwner);
}

FVector AROPLegionArm_PuppetString::GetMuzzleLocation() const
{
    return WireCableComponent->GetComponentLocation();
}

float AROPLegionArm_PuppetString::GetFireDuration(const FVector& TargetLocation) const
{
    return FMath::Max(UE_KINDA_SMALL_NUMBER, static_cast<float>(FVector::Dist(GetMuzzleLocation(), TargetLocation)) / FireSpeed);
}

void AROPLegionArm_PuppetString::LaunchWire(const FVector& TargetLocation, AActor* TargetActor, EROPWireUse Use)
{
    FROPWireShot Shot;
    Shot.TargetLocation = TargetLocation;
    Shot.TargetActor = TargetActor;
    Shot.Use = TargetActor ? Use : EROPWireUse::HitOnly;
    if (const ACharacter* TargetCharacter = Cast<ACharacter>(TargetActor))
    {
        /* 옷자락이나 무기용 뼈는 빼고, 피직스 바디가 있는 몸통 뼈에서 고른다 */
        Shot.TargetBone = TargetCharacter->GetMesh()->FindClosestBone(TargetLocation, nullptr, 0.f, true);
    }

    if (HasAuthority())
    {
        const AGameStateBase* GameState = GetWorld()->GetGameState();
        Shot.ServerTime = GameState ? GameState->GetServerWorldTimeSeconds() : 0.f;
        Shot.ShotCount = WireShot.ShotCount == MAX_uint8 ? 1 : WireShot.ShotCount + 1;
        WireShot = Shot;
        ForceNetUpdate();
    }

    PlayWire(Shot);
}

void AROPLegionArm_PuppetString::SetWireUse(EROPWireUse NewUse)
{
    if (HasAuthority())
    {
        WireShot.Use = NewUse;
        ForceNetUpdate();
    }

    if (!IsNetMode(NM_DedicatedServer))
    {
        ApplyWireUse(NewUse);
    }
}

void AROPLegionArm_PuppetString::ReleaseHeldWire()
{
    /* 데디케이티드 서버는 줄을 그리지 않으므로 알려 준 기록으로 본다 */
    const EROPWireUse CurrentUse = HasAuthority() ? WireShot.Use : WireUse;
    if (CurrentUse == EROPWireUse::Hold)
    {
        SetWireUse(EROPWireUse::HitOnly);
    }
}

void AROPLegionArm_PuppetString::ApplyWireUse(EROPWireUse NewUse)
{
    if (WireUse == NewUse)
    {
        return;
    }
    WireUse = NewUse;

    /* 아직 날아가는 중이면(지연이 있는 화면) 닿은 때부터 센다 */
    if (WirePhase == EROPWirePhase::Attached)
    {
        PhaseTime = 0.f;
    }

    AROPPlayerCameraManager* CameraManager = UROPGameplayFunctionLibrary::GetROPPlayerCameraManager(GetAttachParentActor());
    if (CameraManager && WireTargetActor.IsValid() && (NewUse == EROPWireUse::FlyToTarget || NewUse == EROPWireUse::PullTarget))
    {
        CameraManager->PlayActionCamera(NewUse == EROPWireUse::FlyToTarget ? FlyCameraClass : PullCameraClass, WireTargetActor.Get());
    }
}

void AROPLegionArm_PuppetString::OnRep_WireShot()
{
    /* 이미 보여 주고 있는 발사다. 바뀐 할 일만 반영한다 */
    if (WireShot.ShotCount == PlayedShotCount)
    {
        ApplyWireUse(WireShot.Use);
        return;
    }
    PlayedShotCount = WireShot.ShotCount;

    /* 이미 끝났을 발사는 보여 주지 않는다 (멀리 있다가 이 캐릭터를 처음 받은 경우) */
    const AGameStateBase* GameState = GetWorld()->GetGameState();
    if (GameState && GameState->GetServerWorldTimeSeconds() - WireShot.ServerTime > MaxWireDistance / FireSpeed + RewindDuration)
    {
        return;
    }

    PlayWire(WireShot);
}

void AROPLegionArm_PuppetString::PlayWire(const FROPWireShot& Shot)
{
    if (IsNetMode(NM_DedicatedServer))
    {
        return;
    }

    WireTargetLocation = Shot.TargetLocation;
    WireTargetActor = Shot.TargetActor;
    WireTargetBone = Shot.TargetBone;
    const ACharacter* TargetCharacter = Cast<ACharacter>(Shot.TargetActor);
    SetWireTargetMesh(TargetCharacter && !WireTargetBone.IsNone() ? TargetCharacter->GetMesh() : nullptr);
    WireUse = Shot.Use;
    WirePhase = EROPWirePhase::Fire;
    PhaseTime = 0.f;
    FireDuration = GetFireDuration(Shot.TargetLocation);

    SetWireOut(true);
    UpdateHook(GetMuzzleLocation(), GetMuzzleLocation());

    /* 줄 끝을 갈고리에 붙이고, 줄의 마디를 지금 위치에서 다시 시작한다 (그대로 두면 지난번에 멈춘 자리에서 끌려온다) */
    WireCableComponent->SetAttachEndToComponent(HookMeshComponent);
    WireCableComponent->ReregisterComponent();

    /* 갈고리를 옮긴 다음에 줄을 계산한다. 순서가 뒤집히면 줄 끝이 한 프레임(60fps에서 약 50cm) 뒤처져 갈고리와 떨어져 보인다 */
    WireCableComponent->AddTickPrerequisiteActor(this);
    SetActorTickEnabled(true);
}

void AROPLegionArm_PuppetString::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const float PreviousPhaseTime = PhaseTime;
    PhaseTime += DeltaSeconds;

    /* 날아가는 동안과 박혀 있는 동안은 대상을 따라간다. 돌아올 때는 마지막 자리에서 떠난다 */
    if (WirePhase != EROPWirePhase::Rewind && WireTargetMesh.IsValid())
    {
        WireTargetLocation = WireTargetMesh->GetSocketLocation(WireTargetBone);
    }

    /* 다 날아갔으면 남은 시간을 다음 단계로 넘긴다. 맞았으면 박혀 있고, 아니면 바로 되감는다 */
    if (WirePhase == EROPWirePhase::Fire && PhaseTime >= FireDuration)
    {
        WirePhase = WireUse == EROPWireUse::HitOnly ? EROPWirePhase::Rewind : EROPWirePhase::Attached;
        PhaseTime -= FireDuration;
        if (WireTargetActor.IsValid())
        {
            PlayCameraShake(AttachCameraShake);
        }
    }
    else if (WirePhase == EROPWirePhase::Attached && WireUse == EROPWireUse::PullTarget && PreviousPhaseTime < PullDelay && PhaseTime >= PullDelay)
    {
        PlayCameraShake(PullCameraShake);
    }

    if (WirePhase == EROPWirePhase::Attached && ShouldReleaseHook())
    {
        if (WireUse == EROPWireUse::Repulse)
        {
            PlayRepulseSound();
        }
        WirePhase = EROPWirePhase::Rewind;
        PhaseTime = 0.f;
    }

    if (WirePhase == EROPWirePhase::Rewind && PhaseTime >= RewindDuration)
    {
        FinishWire();
        return;
    }

    /* 쏘는 동안에도 팔은 움직이므로 시작점은 매번 지금 위치를 쓴다 */
    const FVector MuzzleLocation = GetMuzzleLocation();

    /* 갈고리가 나가 있는 정도 : 0 = 팔, 1 = 목표 */
    float OutAlpha = 1.f;
    if (WirePhase == EROPWirePhase::Fire)
    {
        /* 0 -> 1 : 나간다 */
        OutAlpha = PhaseTime / FireDuration;
    }
    else if (WirePhase == EROPWirePhase::Rewind)
    {
        /* 1 -> 0 : 돌아온다 */
        const float RemainingAlpha = 1.f - PhaseTime / RewindDuration;
        OutAlpha = RewindHookCurve.GetRichCurveConst()->Eval(RemainingAlpha);
    }

    UpdateHook(MuzzleLocation, FMath::Lerp(MuzzleLocation, WireTargetLocation, OutAlpha));
}

bool AROPLegionArm_PuppetString::ShouldReleaseHook() const
{
    /* 지연이 있는 화면에서 먼저 놓지 않도록 기다려 주는 시간 */
    constexpr float MaxLateTime = 0.4f;

    const ACharacter* Shooter = Cast<ACharacter>(GetAttachParentActor());
    const AActor* TargetActor = WireTargetActor.Get();
    if (!Shooter || !TargetActor)
    {
        return true;
    }

    if (WireUse == EROPWireUse::HitOnly || WireUse == EROPWireUse::Repulse)
    {
        return true;
    }

    if (WireUse == EROPWireUse::Hold)
    {
        return PhaseTime >= HoldDuration + MaxLateTime;
    }

    if (WireUse == EROPWireUse::FlyToTarget)
    {
        /* 이 화면에서 캐릭터가 출발한 순간 */
        UROPCharacterMovementComponent* Movement = Cast<UROPCharacterMovementComponent>(Shooter->GetCharacterMovement());
        return (Movement && Movement->IsWireFlying()) || PhaseTime >= MaxLateTime;
    }

    /* 다 끌려왔으면 놓는다. 클라이언트에서는 대상이 지연만큼 늦게 끌려오므로 시간이 아니라 거리로 본다.
       벽에 막혀 못 오면 여유 시간 뒤에 놓는다 */
    constexpr float ArriveTolerance = 40.f;
    const bool bArrived = PhaseTime >= PullDelay
        && FVector::Dist2D(Shooter->GetActorLocation(), TargetActor->GetActorLocation()) <= PullEndDistance + ArriveTolerance;
    return bArrived || PhaseTime >= PullDelay + PullDuration + MaxLateTime;
}

void AROPLegionArm_PuppetString::FinishWire()
{
    WirePhase = EROPWirePhase::Stored;
    PhaseTime = 0.f;

    SetWireTargetMesh(nullptr);
    SetWireOut(false);
    SetActorTickEnabled(false);
}

void AROPLegionArm_PuppetString::SetWireOut(bool bOut)
{
    HookMeshComponent->SetVisibility(bOut);
    WireCableComponent->SetVisibility(bOut);
    WireCableComponent->SetComponentTickEnabled(bOut);

    if (bOut)
    {
        ArmMeshComponent->HideBoneByName(StoredWireBoneName, PBO_None);
    }
    else
    {
        ArmMeshComponent->UnHideBoneByName(StoredWireBoneName);
    }
}

void AROPLegionArm_PuppetString::SetWireTargetMesh(USkeletalMeshComponent* TargetMesh)
{
    if (WireTargetMesh.IsValid())
    {
        RemoveTickPrerequisiteComponent(WireTargetMesh.Get());
    }

    WireTargetMesh = TargetMesh;

    if (TargetMesh)
    {
        AddTickPrerequisiteComponent(TargetMesh);
    }
}

void AROPLegionArm_PuppetString::PlayCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass) const
{
    AROPPlayerCameraManager* CameraManager = UROPGameplayFunctionLibrary::GetROPPlayerCameraManager(GetAttachParentActor());
    if (ShakeClass && CameraManager)
    {
        CameraManager->StartCameraShake(ShakeClass);
    }
}

void AROPLegionArm_PuppetString::PlayRepulseSound() const
{
    const USkeletalMeshComponent* TargetMesh = WireTargetMesh.Get();
    const UPhysicalMaterial* PhysicalMaterial = TargetMesh ? TargetMesh->BodyInstance.GetSimplePhysicalMaterial() : nullptr;

    const TObjectPtr<USoundBase>* RepulseSound = PhysicalMaterial ? RepulseSounds.Find(PhysicalMaterial->SurfaceType) : nullptr;
    if (!RepulseSound)
    {
        RepulseSound = RepulseSounds.Find(SurfaceType_Default);
    }

    if (RepulseSound && *RepulseSound)
    {
        UGameplayStatics::PlaySoundAtLocation(this, *RepulseSound, HookMeshComponent->GetComponentLocation());
    }
}

void AROPLegionArm_PuppetString::UpdateHook(const FVector& MuzzleLocation, const FVector& HookLocation)
{
    /* 갈고리 메시는 +X가 끝이다. 돌아올 때도 끝은 목표 쪽을 본다 */
    const FVector WireDirection = (WireTargetLocation - MuzzleLocation).GetSafeNormal();
    HookMeshComponent->SetWorldLocationAndRotation(HookLocation, WireDirection.ToOrientationQuat());

    WireCableComponent->CableLength = static_cast<float>(FVector::Dist(MuzzleLocation, HookLocation)) * WireLengthRatio;
}
