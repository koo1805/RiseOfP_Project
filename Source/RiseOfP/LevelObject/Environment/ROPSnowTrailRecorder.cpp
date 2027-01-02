// 캐릭터가 눈을 밟고 지나간 자리의 기록판 (설명은 헤더).

#include "LevelObject/Environment/ROPSnowTrailRecorder.h"

#include <Camera/PlayerCameraManager.h>
#include <CanvasItem.h>
#include <Character/ROPCharacterBase.h>
#include <Components/CapsuleComponent.h>
#include <Components/SceneComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <Engine/Canvas.h>
#include <Engine/TextureRenderTarget2D.h>
#include <Engine/World.h>
#include <EngineUtils.h>
#include <GameFramework/PlayerController.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <Item/Pickup/ROPItemPickup.h>
#include <Kismet/GameplayStatics.h>
#include <Kismet/KismetMaterialLibrary.h>
#include <Kismet/KismetRenderingLibrary.h>
#include <Materials/MaterialInstanceDynamic.h>
#include <Materials/MaterialParameterCollection.h>

namespace
{
	/** 도형 크기의 기준이 되는 캡슐 반지름 (플레이어, cm) */
	constexpr float ReferenceCapsuleRadius = 35.0f;

	/** 한 프레임에 이보다 멀리 움직였으면 순간 이동으로 보고 사이를 잇지 않는다 (cm) */
	constexpr float MaxStepDistance = 300.0f;

	/** 메워짐을 적용하는 간격 (초). 매 프레임 빼면 16비트 정밀도보다 작아 사라지지 않는다 */
	constexpr float RefillInterval = 0.25f;

	/** 발끝 관절에서 신발 코까지의 길이 (cm) */
	constexpr float ToeCapLength = 9.0f;

	/** 지난번에 찍은 자리에서 이만큼 움직이지 않은 도형은 다시 찍지 않는다 (cm). 누워 있는 시체가 매 프레임 같은 자국을 찍지 않게 한다 */
	constexpr float StillDistance = 1.0f;

	/** 떨어진 아이템 둘레에서 눈이 꺼져 보이는 반지름 (cm) */
	constexpr float PickupRadius = 38.0f;

	/** BN_ 발가락 뼈에서 발바닥까지의 거리 (cm). Bip001 발끝 뼈는 바닥에 붙어 있지만 이 뼈는 떠 있다 */
	constexpr float ReplacedToeHeight = 10.0f;
}

AROPSnowTrailRecorder::AROPSnowTrailRecorder()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bAllowTickOnDedicatedServer = false;
	// 애니메이션이 끝난 뒤의 뼈 위치를 읽는다
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	bReplicates = false;

	auto AddShape = [this](const TCHAR* Bone, const TCHAR* EndBone, float Radius, float BottomOffset, bool bOnlyWhenPlanted = false)
	{
		FROPSnowTrailShape& Shape = Shapes.AddDefaulted_GetRef();
		Shape.BoneName = Bone;
		Shape.EndBoneName = EndBone != nullptr ? FName(EndBone) : NAME_None;
		Shape.Radius = Radius;
		Shape.BottomOffset = BottomOffset;
		Shape.bOnlyWhenPlanted = bOnlyWhenPlanted;
	};

	// 원작 피노 도형 : 양발, 양 종아리, 몸통. 손은 네 발로 걷는 몬스터의 앞발, 나머지는 쓰러졌을 때의 자국
	// 서 있을 때 발목 뼈는 바닥에서 10 cm, 발끝 뼈는 0 cm라 따로 둔다. 반지름을 신발보다 넓게 두어 원작처럼 둥글고 넓은 구멍이 된다
	AddShape(TEXT("Bip001-L-Foot"), nullptr, 14.0f, 10.0f, true);
	AddShape(TEXT("Bip001-R-Foot"), nullptr, 14.0f, 10.0f, true);
	AddShape(TEXT("Bip001-L-Toe0"), nullptr, 14.0f, 0.0f, true);
	Shapes.Last().ExtendFromBoneName = TEXT("Bip001-L-Foot");
	Shapes.Last().ExtendLength = ToeCapLength;
	AddShape(TEXT("Bip001-R-Toe0"), nullptr, 14.0f, 0.0f, true);
	Shapes.Last().ExtendFromBoneName = TEXT("Bip001-R-Foot");
	Shapes.Last().ExtendLength = ToeCapLength;
	AddShape(TEXT("Bip001-L-Calf"), TEXT("Bip001-L-Foot"), 14.0f, 4.0f, true);
	AddShape(TEXT("Bip001-R-Calf"), TEXT("Bip001-R-Foot"), 14.0f, 4.0f, true);
	// 누운 몸은 바닥에서 떠 있으므로 아래로 넉넉히 잡는다. 그래야 깊은 눈에서도 쓰러진 동료와 시체가 묻히지 않고 보인다 (서 있을 때는 닿지 않는 높이)
	AddShape(TEXT("Bip001-L-Hand"), nullptr, 14.0f, 20.0f);
	AddShape(TEXT("Bip001-R-Hand"), nullptr, 14.0f, 20.0f);
	AddShape(TEXT("Bip001-L-Thigh"), TEXT("Bip001-L-Calf"), 18.0f, 30.0f);
	AddShape(TEXT("Bip001-R-Thigh"), TEXT("Bip001-R-Calf"), 18.0f, 30.0f);
	AddShape(TEXT("Bip001-Pelvis"), TEXT("Bip001-Spine1"), 28.0f, 36.0f);
	AddShape(TEXT("Bip001-Spine1"), TEXT("Bip001-Head"), 26.0f, 36.0f);
}

void AROPSnowTrailRecorder::BeginPlay()
{
	Super::BeginPlay();

	if (GetNetMode() == NM_DedicatedServer || TrailTexture == nullptr || TrailParameters == nullptr
		|| StampMaterial == nullptr || MergeMaterial == nullptr || CopyMaterial == nullptr)
	{
		SetActorTickEnabled(false);
		return;
	}

	const int32 Size = TrailTexture->SizeX;
	StampTexture = UKismetRenderingLibrary::CreateRenderTarget2D(this, Size, Size, RTF_R16f, FLinearColor::Black);
	MergedTexture = UKismetRenderingLibrary::CreateRenderTarget2D(this, Size, Size, RTF_R16f, FLinearColor::Black);
	UKismetRenderingLibrary::ClearRenderTarget2D(this, TrailTexture, FLinearColor::Black);
	UKismetRenderingLibrary::ClearRenderTarget2D(this, StampTexture, FLinearColor::Black);

	MergeInstance = UMaterialInstanceDynamic::Create(MergeMaterial, this);
	MergeInstance->SetTextureParameterValue(TEXT("Trail"), TrailTexture);
	MergeInstance->SetTextureParameterValue(TEXT("Stamp"), StampTexture);
	MergeInstance->SetScalarParameterValue(TEXT("AreaSize"), AreaSize);
	CopyInstance = UMaterialInstanceDynamic::Create(CopyMaterial, this);
	CopyInstance->SetTextureParameterValue(TEXT("Source"), MergedTexture);

	UKismetMaterialLibrary::SetScalarParameterValue(this, TrailParameters, TEXT("AreaSize"), AreaSize);
	FindCenter(LastCenter);
}

void AROPSnowTrailRecorder::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	FVector2D Center;
	if (!FindCenter(Center))
	{
		return;
	}

	PendingRefillTime += DeltaSeconds;
	const bool bRefill = RefillTime > 0.0f && PendingRefillTime >= RefillInterval;
	const float FadeAmount = bRefill ? PendingRefillTime / RefillTime : 0.0f;

	TArray<FStamp> Stamps;
	GatherStamps(Center, Stamps);

	if (bRefill)
	{
		PendingRefillTime = 0.0f;
	}

	// 아무도 눈을 밟지 않고 메울 때도 아니면 텍스처는 그대로 둔다. 구역 이동은 다음 갱신 때 한꺼번에 처리된다
	if (Stamps.IsEmpty() && !bRefill)
	{
		return;
	}

	DrawStamps(Stamps);
	MergeStamps(Center, FadeAmount);
}

bool AROPSnowTrailRecorder::FindCenter(FVector2D& OutCenter) const
{
	const APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	if (Controller == nullptr)
	{
		return false;
	}
	if (const APawn* Pawn = Controller->GetPawn())
	{
		OutCenter = FVector2D(Pawn->GetActorLocation());
		return true;
	}
	if (Controller->PlayerCameraManager != nullptr)
	{
		OutCenter = FVector2D(Controller->PlayerCameraManager->GetCameraLocation());
		return true;
	}
	return false;
}

void AROPSnowTrailRecorder::GatherStamps(const FVector2D& Center, TArray<FStamp>& OutStamps)
{
	for (auto It = PreviousPoints.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}

	for (TActorIterator<AROPCharacterBase> It(GetWorld()); It; ++It)
	{
		const AROPCharacterBase* Character = *It;
		const bool bInRange = FVector2D::DistSquared(FVector2D(Character->GetActorLocation()), Center) <= FMath::Square(CharacterRange);
		if (!bInRange || Character->IsHidden())
		{
			PreviousPoints.Remove(Character);
			continue;
		}
		GatherCharacterStamps(*Character, OutStamps);
	}

	// 떨어진 아이템은 눈을 누를 뼈가 없어 깊은 눈에 묻힌다. 움직이지 않으므로 메울 때마다 한 번씩만 누른다
	if (RefillTime > 0.0f && PendingRefillTime >= RefillInterval)
	{
		for (TActorIterator<AROPItemPickup> It(GetWorld()); It; ++It)
		{
			const FVector Location = It->GetActorLocation();
			const float Depth = FVector2D::DistSquared(FVector2D(Location), Center) <= FMath::Square(CharacterRange) ? CalcPressDepth(Location, **It) : 0.0f;
			if (Depth > 0.0f)
			{
				FStamp& Stamp = OutStamps.AddDefaulted_GetRef();
				Stamp.Location = FVector2D(Location);
				Stamp.Radius = PickupRadius;
				Stamp.Depth = Depth;
			}
		}
	}
}

void AROPSnowTrailRecorder::GatherCharacterStamps(const AROPCharacterBase& Character, TArray<FStamp>& OutStamps)
{
	const USkeletalMeshComponent* Mesh = Character.GetMesh();
	const UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
	if (Mesh == nullptr || Mesh->GetSkeletalMeshAsset() == nullptr || Capsule == nullptr)
	{
		return;
	}

	// 알레키노 2페이즈는 Bip001 팔다리 뼈가 실제 팔다리에서 40~70 cm 떨어져 있다. 진짜 팔다리인 BN_ 뼈가 있으면 그쪽을 읽는다
	static const TMap<FName, FName> ReplacedBones = {
		{ TEXT("Bip001-L-Foot"), TEXT("BN_L_Foot") }, { TEXT("Bip001-R-Foot"), TEXT("BN_R_Foot") },
		{ TEXT("Bip001-L-Toe0"), TEXT("BN_L_Toe") }, { TEXT("Bip001-R-Toe0"), TEXT("BN_R_Toe") },
		{ TEXT("Bip001-L-Calf"), TEXT("BN_L_Calf") }, { TEXT("Bip001-R-Calf"), TEXT("BN_R_Calf") },
		{ TEXT("Bip001-L-Thigh"), TEXT("BN_L_Thigh") }, { TEXT("Bip001-R-Thigh"), TEXT("BN_R_Thigh") },
		{ TEXT("Bip001-L-Hand"), TEXT("BN_L_Hand") }, { TEXT("Bip001-R-Hand"), TEXT("BN_R_Hand") },
	};
	const bool bReplaceBones = Mesh->GetBoneIndex(TEXT("BN_L_Foot")) != INDEX_NONE;
	auto FindBone = [bReplaceBones](const FName& BoneName)
	{
		const FName* Replaced = bReplaceBones ? ReplacedBones.Find(BoneName) : nullptr;
		return Replaced != nullptr ? *Replaced : BoneName;
	};

	const float MaxPlantedDistance = PlantedMaxSpeed * GetWorld()->GetDeltaSeconds();
	const float Scale = FMath::Clamp(Capsule->GetScaledCapsuleRadius() / ReferenceCapsuleRadius, 1.0f, 2.5f);

	TArray<FVector>& Previous = PreviousPoints.FindOrAdd(&Character);
	const bool bHasPrevious = Previous.Num() == Shapes.Num() * 2;
	// 메울 때는 가만히 있는 몸 밑도 같이 메워지므로 그때만 다시 누른다
	const bool bRefill = RefillTime > 0.0f && PendingRefillTime >= RefillInterval;
	Previous.SetNumZeroed(Shapes.Num() * 2);

	for (int32 Index = 0; Index < Shapes.Num(); ++Index)
	{
		const FROPSnowTrailShape& Shape = Shapes[Index];
		const FName BoneName = FindBone(Shape.BoneName);
		const FName EndBoneName = FindBone(Shape.EndBoneName);
		const FName ExtendFromBoneName = FindBone(Shape.ExtendFromBoneName);
		if (Mesh->GetBoneIndex(BoneName) == INDEX_NONE)
		{
			continue;
		}

		const FVector Start = Mesh->GetBoneLocation(BoneName);
		bool bHasEnd = !EndBoneName.IsNone() && Mesh->GetBoneIndex(EndBoneName) != INDEX_NONE;
		FVector End = bHasEnd ? Mesh->GetBoneLocation(EndBoneName) : Start;
		if (!bHasEnd && Shape.ExtendLength > 0.0f && Mesh->GetBoneIndex(ExtendFromBoneName) != INDEX_NONE)
		{
			const FVector Direction = (Start - Mesh->GetBoneLocation(ExtendFromBoneName)).GetSafeNormal2D();
			End = Start + Direction * Shape.ExtendLength * Scale;
			bHasEnd = true;
		}

		const FVector LastStart = bHasPrevious ? Previous[Index * 2] : Start;
		const FVector LastEnd = bHasPrevious ? Previous[Index * 2 + 1] : End;
		if (bHasPrevious && !bRefill && FVector::Dist(LastStart, Start) < StillDistance && FVector::Dist(LastEnd, End) < StillDistance)
		{
			continue;
		}
		Previous[Index * 2] = Start;
		Previous[Index * 2 + 1] = End;

		// 막대를 따라 공을 놓고, 공마다 지난 위치부터 지금까지의 길을 채운다
		const float Radius = Shape.Radius * Scale;
		const bool bReplacedToe = bReplaceBones && BoneName != Shape.BoneName && !ExtendFromBoneName.IsNone();
		const float Bottom = Shape.BottomOffset * Scale + (bReplacedToe ? ReplacedToeHeight : 0.0f);
		const int32 NumAlong = bHasEnd ? FMath::Clamp(FMath::CeilToInt32(FVector::Dist2D(Start, End) / Radius) + 1, 2, 8) : 1;
		for (int32 Along = 0; Along < NumAlong; ++Along)
		{
			const float Alpha = NumAlong > 1 ? static_cast<float>(Along) / (NumAlong - 1) : 0.0f;
			const FVector Current = FMath::Lerp(Start, End, Alpha);
			const float Depth = CalcPressDepth(Current - FVector(0.0, 0.0, Bottom), Character);
			if (Depth <= 0.0f)
			{
				continue;
			}

			const FVector Last = FMath::Lerp(LastStart, LastEnd, Alpha);
			const float Distance = FVector::Dist2D(Last, Current);
			if (Shape.bOnlyWhenPlanted && Distance > MaxPlantedDistance)
			{
				continue;
			}
			const int32 NumSteps = Distance < MaxStepDistance ? FMath::Clamp(FMath::CeilToInt32(Distance / (Radius * 0.5f)), 1, 32) : 1;

			// 사이 길은 지난 위치에서도 눈을 누르고 있었을 때만 잇는다 (끌린 자국). 들었다 내디딘 발이 긴 줄로 남지 않게 한다
			const float PathDepth = NumSteps > 1 ? FMath::Min(Depth, CalcPressDepth(Last - FVector(0.0, 0.0, Bottom), Character)) : 0.0f;
			for (int32 Step = 1; Step <= NumSteps; ++Step)
			{
				const float StepDepth = Step == NumSteps ? Depth : PathDepth;
				if (StepDepth <= 0.0f)
				{
					continue;
				}
				FStamp& Stamp = OutStamps.AddDefaulted_GetRef();
				Stamp.Location = FVector2D(FMath::Lerp(Last, Current, static_cast<float>(Step) / NumSteps));
				Stamp.Radius = Radius;
				Stamp.Depth = StepDepth;
			}
		}
	}
}

float AROPSnowTrailRecorder::CalcPressDepth(const FVector& ShapeBottom, const AActor& IgnoredActor) const
{
	// 눈 표면보다 높은 도형은 여기서 바닥을 못 찾아 끝난다. 발이 바닥에 살짝 묻힌 경우를 위해 위에서 시작한다
	const FVector TraceStart = ShapeBottom + FVector(0.0, 0.0, 40.0);
	const FVector TraceEnd = ShapeBottom - FVector(0.0, 0.0, SnowDepth);
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPSnowTrail), false, &IgnoredActor);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ROPCollision::LIK, Params) || Hit.bStartPenetrating)
	{
		return 0.0f;
	}
	const float HeightAboveGround = FMath::Max(0.0f, static_cast<float>(ShapeBottom.Z - Hit.ImpactPoint.Z));
	return FMath::Clamp(1.0f - HeightAboveGround / SnowDepth, 0.0f, 1.0f);
}

void AROPSnowTrailRecorder::DrawStamps(const TArray<FStamp>& Stamps)
{
	UKismetRenderingLibrary::ClearRenderTarget2D(this, StampTexture, FLinearColor::Black);
	if (Stamps.IsEmpty())
	{
		return;
	}

	// 깊은 자국을 나중에 그려서 얕은 자국이 덮지 못하게 한다
	TArray<FStamp> Sorted = Stamps;
	Sorted.Sort([](const FStamp& A, const FStamp& B) { return A.Depth < B.Depth; });

	UCanvas* Canvas = nullptr;
	FVector2D CanvasSize;
	FDrawToRenderTargetContext Context;
	UKismetRenderingLibrary::BeginDrawCanvasToRenderTarget(this, StampTexture, Canvas, CanvasSize, Context);
	if (Canvas != nullptr)
	{
		const double PixelsPerCm = CanvasSize.X / AreaSize;
		// 원마다 사각형을 따로 그리면 그리기 명령이 원의 수만큼 나간다. 삼각형을 모아 한 번에 그린다
		TArray<FCanvasUVTri> Triangles;
		Triangles.Reserve(Sorted.Num() * 2);
		for (const FStamp& Stamp : Sorted)
		{
			const double Radius = Stamp.Radius * PixelsPerCm;
			const FVector2D Pixel(FMath::Frac(Stamp.Location.X / AreaSize) * CanvasSize.X, FMath::Frac(Stamp.Location.Y / AreaSize) * CanvasSize.Y);
			// 텍스처 끝에 걸친 자국은 반대쪽에도 그린다
			for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
			{
				for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
				{
					const FVector2D Position = Pixel + FVector2D(OffsetX, OffsetY) * CanvasSize;
					if (Position.X + Radius <= 0.0 || Position.Y + Radius <= 0.0 || Position.X - Radius >= CanvasSize.X || Position.Y - Radius >= CanvasSize.Y)
					{
						continue;
					}
					const FVector2D Min = Position - FVector2D(Radius);
					const FVector2D Max = Position + FVector2D(Radius);
					FCanvasUVTri Triangle;
					Triangle.V0_Color = Triangle.V1_Color = Triangle.V2_Color = FLinearColor(Stamp.Depth, 0.0f, 0.0f, 1.0f);
					Triangle.V0_Pos = Min;
					Triangle.V0_UV = FVector2D(0.0, 0.0);
					Triangle.V1_Pos = FVector2D(Max.X, Min.Y);
					Triangle.V1_UV = FVector2D(1.0, 0.0);
					Triangle.V2_Pos = Max;
					Triangle.V2_UV = FVector2D(1.0, 1.0);
					Triangles.Add(Triangle);
					Triangle.V1_Pos = Max;
					Triangle.V1_UV = FVector2D(1.0, 1.0);
					Triangle.V2_Pos = FVector2D(Min.X, Max.Y);
					Triangle.V2_UV = FVector2D(0.0, 1.0);
					Triangles.Add(Triangle);
				}
			}
		}
		if (!Triangles.IsEmpty())
		{
			FCanvasTriangleItem Item(FVector2D::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector, nullptr);
			Item.TriangleList = MoveTemp(Triangles);
			Item.MaterialRenderProxy = StampMaterial->GetRenderProxy();
			Canvas->DrawItem(Item);
		}
	}
	UKismetRenderingLibrary::EndDrawCanvasToRenderTarget(this, Context);
}

void AROPSnowTrailRecorder::MergeStamps(const FVector2D& Center, float FadeAmount)
{
	MergeInstance->SetVectorParameterValue(TEXT("Centers"), FLinearColor(LastCenter.X, LastCenter.Y, Center.X, Center.Y));
	MergeInstance->SetScalarParameterValue(TEXT("Fade"), FadeAmount);
	UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, MergedTexture, MergeInstance);
	UKismetRenderingLibrary::DrawMaterialToRenderTarget(this, TrailTexture, CopyInstance);

	UKismetMaterialLibrary::SetScalarParameterValue(this, TrailParameters, TEXT("CenterX"), Center.X);
	UKismetMaterialLibrary::SetScalarParameterValue(this, TrailParameters, TEXT("CenterY"), Center.Y);
	LastCenter = Center;
}
