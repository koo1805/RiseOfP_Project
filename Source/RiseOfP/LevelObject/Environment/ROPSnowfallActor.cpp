// 카메라 주변 눈 내림 (원작 구조 아님, 설명은 헤더).

#include "LevelObject/Environment/ROPSnowfallActor.h"

#include <Camera/PlayerCameraManager.h>
#include <Components/SceneComponent.h>
#include <GameFramework/Pawn.h>
#include <Kismet/GameplayStatics.h>
#include <NiagaraComponent.h>
#include <NiagaraSystem.h>

AROPSnowfallActor::AROPSnowfallActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	bReplicates = false;
}

void AROPSnowfallActor::BeginPlay()
{
	Super::BeginPlay();

	// 데디케이티드 서버는 화면이 없으므로 눈을 만들지 않는다.
	if (GetNetMode() == NM_DedicatedServer || SnowSystem == nullptr)
	{
		SetActorTickEnabled(false);
		return;
	}

	SnowComponent = NewObject<UNiagaraComponent>(this, TEXT("Snowfall"));
	SnowComponent->SetAsset(SnowSystem);
	SnowComponent->SetUsingAbsoluteLocation(true);
	SnowComponent->SetUsingAbsoluteRotation(true);
	SnowComponent->SetupAttachment(GetRootComponent());
	SnowComponent->RegisterComponent();
	SnowComponent->Activate(true);
}

bool AROPSnowfallActor::IsInsideBlocker(const FVector& WorldLocation) const
{
	for (const FROPSnowBlockerBox& Box : BlockerBoxes)
	{
		const FVector Local = Box.Transform.InverseTransformPositionNoScale(WorldLocation);
		const FVector Ext = Box.Extent + FVector(BlockerMargin);
		if (FMath::Abs(Local.X) <= Ext.X && FMath::Abs(Local.Y) <= Ext.Y && FMath::Abs(Local.Z) <= Ext.Z)
		{
			return true;
		}
	}
	return false;
}

void AROPSnowfallActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (SnowComponent == nullptr)
	{
		return;
	}

	const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (Camera == nullptr)
	{
		return;
	}

	// 시점이 캐릭터 방(장비 창 배경)에 가 있는 동안은 눈이 따라가지 않는다.
	if (Cast<APawn>(Camera->GetViewTarget()) == nullptr)
	{
		return;
	}

	const FVector CameraLocation = Camera->GetCameraLocation();
	SnowComponent->SetWorldLocation(CameraLocation + CameraOffset);

	const float Target = IsInsideBlocker(CameraLocation) ? 0.0f : 1.0f;
	CurrentScale = FMath::FInterpConstantTo(CurrentScale, Target, DeltaSeconds, FadeSpeed);
	SnowComponent->SetVariableFloat(TEXT("SpawnScale"), CurrentScale);
}
