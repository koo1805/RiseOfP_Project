// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPLegionArm_PuppetString.h"
#include <CableComponent.h>
#include <Camera/ROPActionCamera.h>
#include <Camera/ROPPlayerCameraManager.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Components/SkeletalMeshComponent.h>
#include <Components/StaticMeshComponent.h>
#include <GameFramework/Character.h>
#include <GameFramework/GameStateBase.h>
#include <Net/UnrealNetwork.h>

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
    WireCableComponent->NumSegments = 16;
    WireCableComponent->NumSides = 6;
    WireCableComponent->SolverIterations = 8;
    WireCableComponent->CableWidth = 2.5f;
    WireCableComponent->CableGravityScale = 0.5f;
    WireCableComponent->SetCanEverAffectNavigation(false);
    WireCableComponent->SetVisibility(false);
    WireCableComponent->PrimaryComponentTick.bStartWithTickEnabled = false;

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

void AROPLegionArm_PuppetString::LaunchWire(const FVector& TargetLocation, AActor* TargetActor, bool bPullTarget)
{
    FROPWireShot Shot;
    Shot.TargetLocation = TargetLocation;
    Shot.TargetActor = TargetActor;
    Shot.bPullTarget = TargetActor && bPullTarget;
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

void AROPLegionArm_PuppetString::CancelPull()
{
    bPullingTarget = false;

    if (HasAuthority() && WireShot.bPullTarget)
    {
        WireShot.bPullTarget = false;
        ForceNetUpdate();
    }
}

void AROPLegionArm_PuppetString::OnRep_WireShot()
{
    /* 이미 보여 주고 있는 발사다. 끌어오기를 그만둔 것만 반영한다 */
    if (WireShot.ShotCount == PlayedShotCount)
    {
        bPullingTarget = WireShot.bPullTarget;
        return;
    }
    PlayedShotCount = WireShot.ShotCount;

    /* 이미 끝났을 발사는 보여 주지 않는다 (멀리 있다가 이 캐릭터를 처음 받은 경우) */
    const AGameStateBase* GameState = GetWorld()->GetGameState();
    if (GameState && GameState->GetServerWorldTimeSeconds() - WireShot.ServerTime > FireDuration + RewindDuration)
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
    bPullingTarget = Shot.bPullTarget;
    WirePhase = EROPWirePhase::Fire;
    PhaseTime = 0.f;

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
    const AActor* TargetActor = WireTargetActor.Get();
    if (WirePhase != EROPWirePhase::Rewind && WireTargetMesh.IsValid())
    {
        WireTargetLocation = WireTargetMesh->GetSocketLocation(WireTargetBone);
    }

    /* 다 날아갔으면 남은 시간을 다음 단계로 넘긴다. 끌어오는 대상이면 박혀 있고, 아니면 바로 되감는다 */
    if (WirePhase == EROPWirePhase::Fire && PhaseTime >= FireDuration)
    {
        WirePhase = bPullingTarget ? EROPWirePhase::Attached : EROPWirePhase::Rewind;
        PhaseTime -= FireDuration;

        if (TargetActor)
        {
            PlayCameraShake(AttachCameraShake);
        }
        if (bPullingTarget)
        {
            if (AROPPlayerCameraManager* CameraManager = UROPGameplayFunctionLibrary::GetROPPlayerCameraManager(GetAttachParentActor()))
            {
                CameraManager->PlayActionCamera(PullCameraClass, WireTargetActor.Get());
            }
        }
    }
    else if (WirePhase == EROPWirePhase::Attached && PreviousPhaseTime < PullDelay && PhaseTime >= PullDelay)
    {
        PlayCameraShake(PullCameraShake);
    }

    /* 다 끌려왔거나 대상이 사라졌으면 되감는다.
       클라이언트에서는 대상이 지연만큼 늦게 끌려오므로 시간이 아니라 거리로 본다. 벽에 막혀 못 오면 여유 시간 뒤에 놓는다 */
    if (WirePhase == EROPWirePhase::Attached)
    {
        constexpr float ArriveTolerance = 40.f;
        constexpr float MaxLateTime = 0.4f;

        const AActor* Puller = GetAttachParentActor();
        const bool bArrived = PhaseTime >= PullDelay && Puller && TargetActor
            && FVector::Dist2D(Puller->GetActorLocation(), TargetActor->GetActorLocation()) <= PullEndDistance + ArriveTolerance;

        if (bArrived || !TargetActor || PhaseTime >= PullDelay + PullDuration + MaxLateTime)
        {
            WirePhase = EROPWirePhase::Rewind;
            PhaseTime = 0.f;
        }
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
        const float ReturnedAlpha = PhaseTime / RewindDuration;
        OutAlpha = 1.f - ReturnedAlpha;
    }

    UpdateHook(MuzzleLocation, FMath::Lerp(MuzzleLocation, WireTargetLocation, OutAlpha));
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

void AROPLegionArm_PuppetString::UpdateHook(const FVector& MuzzleLocation, const FVector& HookLocation)
{
    /* 갈고리 메시는 +X가 끝이다. 돌아올 때도 끝은 목표 쪽을 본다 */
    const FVector WireDirection = (WireTargetLocation - MuzzleLocation).GetSafeNormal();
    HookMeshComponent->SetWorldLocationAndRotation(HookLocation, WireDirection.ToOrientationQuat());

    const float Slack = WirePhase == EROPWirePhase::Rewind ? RewindSlack : FireSlack;
    WireCableComponent->CableLength = FVector::Dist(MuzzleLocation, HookLocation) * Slack;
}
