// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBreakableWall.h"
#include <Components/AudioComponent.h>
#include <Components/BoxComponent.h>
#include <Components/MeshComponent.h>
#include <GameFramework/GameStateBase.h>
#include <Net/UnrealNetwork.h>
#include <NiagaraComponent.h>
#include <Character/Player/ROPPlayerCharacter.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Spawner/ROPEnemySpawner.h>

const FName AROPBreakableWall::IntactTag = TEXT("Intact");
const FName AROPBreakableWall::DebrisTag = TEXT("Debris");

AROPBreakableWall::AROPBreakableWall()
{
    /* 파편이 날아다니는 동안만 켠다 */
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    bReplicates = true;

    SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
    checkf(SceneRoot, TEXT("[%s], Invalid SceneRoot"), LOG_CALLINFO);
    SetRootComponent(SceneRoot);

    /* 캐릭터, 카메라, 공격과 타겟잠금의 가림 판정을 모두 막는다 */
    Blocker = CreateDefaultSubobject<UBoxComponent>(TEXT("Blocker"));
    checkf(Blocker, TEXT("[%s], Invalid Blocker"), LOG_CALLINFO);
    Blocker->SetupAttachment(SceneRoot);
    Blocker->SetCollisionProfileName(TEXT("BlockAll"));
    Blocker->SetBoxExtent(FVector(200.f, 40.f, 200.f));
    /* 내비메시는 벽이 깨진 뒤의 길로 구워 둔다 */
    Blocker->SetCanEverAffectNavigation(false);

    BreakTrigger = CreateDefaultSubobject<UBoxComponent>(TEXT("BreakTrigger"));
    checkf(BreakTrigger, TEXT("[%s], Invalid BreakTrigger"), LOG_CALLINFO);
    BreakTrigger->SetupAttachment(SceneRoot);
    BreakTrigger->SetCollisionProfileName(TEXT("OverlapOnlyPawn"));
    // 이 프로필은 시야(Visibility)를 막는다. 그대로 두면 벽이 깨지기 전까지 몬스터가 이 구역 너머의 플레이어를 보지 못한다
    BreakTrigger->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
    BreakTrigger->SetBoxExtent(FVector(500.f, 1000.f, 200.f));
    BreakTrigger->SetCanEverAffectNavigation(false);

    BurstOrigin = CreateDefaultSubobject<USceneComponent>(TEXT("BurstOrigin"));
    checkf(BurstOrigin, TEXT("[%s], Invalid BurstOrigin"), LOG_CALLINFO);
    BurstOrigin->SetupAttachment(SceneRoot);

    BreakEffect = CreateDefaultSubobject<UNiagaraComponent>(TEXT("BreakEffect"));
    checkf(BreakEffect, TEXT("[%s], Invalid BreakEffect"), LOG_CALLINFO);
    BreakEffect->SetupAttachment(SceneRoot);
    BreakEffect->SetAutoActivate(false);

    BreakAudio = CreateDefaultSubobject<UAudioComponent>(TEXT("BreakAudio"));
    checkf(BreakAudio, TEXT("[%s], Invalid BreakAudio"), LOG_CALLINFO);
    BreakAudio->SetupAttachment(SceneRoot);
    BreakAudio->SetAutoActivate(false);
}

#pragma region [Parent Functions Override]
void AROPBreakableWall::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);

    DOREPLIFETIME(AROPBreakableWall, bBroken);
    DOREPLIFETIME(AROPBreakableWall, BreakServerTime);
}

void AROPBreakableWall::BeginPlay()
{
    Super::BeginPlay();

    if (HasAuthority())
    {
        BreakTrigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleTriggerBeginOverlap);
    }
}

void AROPBreakableWall::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    DebrisElapsed += DeltaSeconds;
    if (DebrisElapsed < DebrisLifeTime)
    {
        return;
    }

    /* 바닥에 놓인 파편이 녹아 사라진다. 크기는 그대로 두고 머티리얼만 바꾼다 */
    const float Dissolve = 1.f - (DebrisElapsed - DebrisLifeTime) / DebrisFadeTime;
    const bool bFinished = Dissolve <= 0.f;
    for (const TWeakObjectPtr<UMeshComponent>& Debris : FlyingDebris)
    {
        UMeshComponent* Mesh = Debris.Get();
        if (!Mesh)
        {
            continue;
        }

        if (bFinished)
        {
            Mesh->SetSimulatePhysics(false);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetVisibility(false);
        }
        else
        {
            Mesh->SetScalarParameterValueOnMaterials(DissolveParameterName, Dissolve);
        }
    }

    if (bFinished)
    {
        FlyingDebris.Reset();
        SetActorTickEnabled(false);
    }
}
#pragma endregion

#pragma region [Member Functions]
void AROPBreakableWall::Break(AROPCharacterBase* Breaker)
{
    if (!HasAuthority() || bBroken || IsActorBeingDestroyed())
    {
        return;
    }

    /* 상태보다 먼저 정한다 (OnRep에서 쓴다) */
    const AGameStateBase* GameState = GetWorld()->GetGameState();
    BreakServerTime = GameState ? static_cast<float>(GameState->GetServerWorldTimeSeconds()) : 0.f;

    bBroken = true;
    OnRep_Broken(); // 서버에서는 자동으로 불리지 않는다
    ForceNetUpdate();

    UE_LOG(LogROPGame, Log, TEXT("Breakable wall broken : Wall[%s] Spawner[%s]"), *GetName(), *GetNameSafe(LinkedSpawner));

    /* 막던 충돌이 꺼진 뒤에 스폰한다 */
    if (LinkedSpawner)
    {
        LinkedSpawner->SpawnEnemies(Breaker);
    }
}

void AROPBreakableWall::HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
    UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
    /* 몬스터가 지나가서는 깨지지 않는다 (원작 DestructionTargetType PC) */
    if (AROPPlayerCharacter* Player = Cast<AROPPlayerCharacter>(OtherActor))
    {
        Break(Player);
    }
}

void AROPBreakableWall::OnRep_Broken()
{
    if (bBroken)
    {
        ApplyBroken(ShouldPlayBreakEffects());
    }
}

void AROPBreakableWall::ApplyBroken(bool bPlayEffects)
{
    if (bBrokenApplied)
    {
        return;
    }
    bBrokenApplied = true;

    Blocker->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    BreakTrigger->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    for (UMeshComponent* Mesh : GetTaggedMeshes(IntactTag))
    {
        Mesh->SetVisibility(false);
    }

    if (!bPlayEffects)
    {
        for (UMeshComponent* Mesh : GetTaggedMeshes(DebrisTag))
        {
            Mesh->SetVisibility(false);
        }
        return;
    }

    LaunchDebris();
    BreakEffect->Activate(true);
    BreakAudio->Play();
}

void AROPBreakableWall::LaunchDebris()
{
    const FVector Origin = BurstOrigin->GetComponentLocation();

    for (UMeshComponent* Mesh : GetTaggedMeshes(DebrisTag))
    {
        Mesh->SetVisibility(true);

        /* 지형에만 부딪힌다. 캐릭터와 서로 밀면 서버와 클라이언트의 위치가 어긋난다 */
        Mesh->SetCollisionObjectType(ECC_PhysicsBody);
        Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
        Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
        Mesh->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
        Mesh->SetSimulatePhysics(true);

        /* 메시 원점이 모두 벽 가운데라 조각의 실제 위치는 범위 중심으로 구한다 */
        const FVector Direction = (Mesh->Bounds.Origin - Origin).GetSafeNormal();
        const float Speed = DebrisSpeed * FMath::FRandRange(0.7f, 1.3f);
        Mesh->SetPhysicsLinearVelocity(Direction * Speed + FVector::UpVector * DebrisUpSpeed);
        Mesh->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * DebrisSpinSpeed);

        FlyingDebris.Add(Mesh);
    }

    DebrisElapsed = 0.f;
    SetActorTickEnabled(!FlyingDebris.IsEmpty());
}

bool AROPBreakableWall::ShouldPlayBreakEffects() const
{
    if (GetNetMode() == NM_DedicatedServer)
    {
        return false;
    }

    /* GameState가 아직 없으면 접속 직후이므로 이미 깨진 벽으로 본다 */
    const AGameStateBase* GameState = GetWorld()->GetGameState();
    return GameState && GameState->GetServerWorldTimeSeconds() - BreakServerTime < 2.0;
}

TArray<UMeshComponent*> AROPBreakableWall::GetTaggedMeshes(FName Tag) const
{
    TArray<UMeshComponent*> Result;
    TInlineComponentArray<UMeshComponent*> Meshes(this);
    for (UMeshComponent* Mesh : Meshes)
    {
        if (Mesh->ComponentHasTag(Tag))
        {
            Result.Add(Mesh);
        }
    }
    return Result;
}
#pragma endregion
