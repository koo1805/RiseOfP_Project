#include "ROPTopDownHeightEditorLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/SceneCapture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Math/Float16.h"
#include "Misc/PackageName.h"
#include "TextureResource.h"

FString UROPTopDownHeightEditorLibrary::BakeTopDownHeight(const FString& TexturePath, FVector2D MinCorner, float SizeCm, int32 Resolution,
	float CameraZ, float FloorZ, const TArray<FString>& IgnoreNames, int32 OpenPixels)
{
	UWorld* World = GEditor != nullptr ? GEditor->GetEditorWorldContext().World() : nullptr;
	if (World == nullptr || GEditor->PlayWorld != nullptr || SizeCm <= 0.0f || Resolution < 16 || Resolution > 8192)
	{
		return TEXT("ERROR: no editor world, play mode running, or bad size");
	}

	UTextureRenderTarget2D* Target = NewObject<UTextureRenderTarget2D>(GetTransientPackage());
	Target->RenderTargetFormat = RTF_R32f;
	Target->ClearColor = FLinearColor::Black;
	Target->InitAutoFormat(Resolution, Resolution);
	Target->UpdateResourceImmediate(true);

	FActorSpawnParameters SpawnParams;
	SpawnParams.ObjectFlags = RF_Transient;
	const FVector CameraLocation(MinCorner.X + SizeCm * 0.5, MinCorner.Y + SizeCm * 0.5, CameraZ);
	ASceneCapture2D* CaptureActor = World->SpawnActor<ASceneCapture2D>(CameraLocation, FRotator(-90.0, 0.0, 0.0), SpawnParams);
	if (CaptureActor == nullptr)
	{
		return TEXT("ERROR: capture actor spawn failed");
	}

	USceneCaptureComponent2D* Capture = CaptureActor->GetCaptureComponent2D();
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->ProjectionType = ECameraProjectionMode::Orthographic;
	Capture->OrthoWidth = SizeCm;
	// 자동 계산은 카메라 평면을 뒤로 옮겨 깊이가 어긋난다
	Capture->bAutoCalculateOrthoPlanes = false;
	Capture->bUpdateOrthoPlanes = false;
	Capture->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
	Capture->TextureTarget = Target;
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetTranslucency(false);
	Capture->ShowFlags.SetParticles(false);
	Capture->ShowFlags.SetInstancedFoliage(false);
	Capture->ShowFlags.SetInstancedGrass(false);
	Capture->ShowFlags.SetDistanceCulledPrimitives(true);

	int32 NumHidden = 0;
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		TInlineComponentArray<UPrimitiveComponent*> Primitives(*It);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			bool bIgnore = It->IsHidden() || Primitive->bHiddenInGame;
			const UStaticMeshComponent* MeshComponent = Cast<UStaticMeshComponent>(Primitive);
			if (!bIgnore && MeshComponent != nullptr && MeshComponent->GetStaticMesh() != nullptr)
			{
				const FString MeshName = MeshComponent->GetStaticMesh()->GetName();
				bIgnore = IgnoreNames.ContainsByPredicate([&MeshName](const FString& Part) { return MeshName.Contains(Part); });
			}
			if (bIgnore)
			{
				Capture->HiddenComponents.Add(Primitive);
				++NumHidden;
			}
		}
	}

	Capture->CaptureScene();

	TArray<FLinearColor> Pixels;
	FTextureRenderTargetResource* Resource = Target->GameThread_GetRenderTargetResource();
	const bool bRead = Resource != nullptr && Resource->ReadLinearColorPixels(Pixels, FReadSurfaceDataFlags(RCM_MinMax));
	World->DestroyActor(CaptureActor);
	if (!bRead || Pixels.Num() != Resolution * Resolution)
	{
		return TEXT("ERROR: reading the depth failed");
	}

	// 화면 오른쪽 = +Y, 아래 = -X → 텍셀 (X, Y)로 옮긴다
	TArray<float> Heights;
	Heights.SetNumUninitialized(Resolution * Resolution);
	for (int32 IY = 0; IY < Resolution; ++IY)
	{
		for (int32 IX = 0; IX < Resolution; ++IX)
		{
			const float Depth = Pixels[(Resolution - 1 - IX) * Resolution + IY].R;
			Heights[IY * Resolution + IX] = FMath::Clamp(CameraZ - Depth, FloorZ, CameraZ);
		}
	}

	// 얇은 것 지우기 : 주변 최솟값 → 주변 최댓값
	auto FilterPass = [&Heights, Resolution](int32 Radius, bool bMin)
	{
		const TArray<float> Source = Heights;
		for (int32 IY = 0; IY < Resolution; ++IY)
		{
			for (int32 IX = 0; IX < Resolution; ++IX)
			{
				float Value = Source[IY * Resolution + IX];
				for (int32 OY = FMath::Max(0, IY - Radius); OY <= FMath::Min(Resolution - 1, IY + Radius); ++OY)
				{
					for (int32 OX = FMath::Max(0, IX - Radius); OX <= FMath::Min(Resolution - 1, IX + Radius); ++OX)
					{
						const float Other = Source[OY * Resolution + OX];
						Value = bMin ? FMath::Min(Value, Other) : FMath::Max(Value, Other);
					}
				}
				Heights[IY * Resolution + IX] = Value;
			}
		}
	};
	if (OpenPixels > 0)
	{
		FilterPass(OpenPixels, true);
		FilterPass(OpenPixels, false);
	}

	float MinHeight = TNumericLimits<float>::Max();
	float MaxHeight = TNumericLimits<float>::Lowest();
	TArray<FFloat16> Meters;
	Meters.SetNumUninitialized(Heights.Num());
	for (int32 Index = 0; Index < Heights.Num(); ++Index)
	{
		MinHeight = FMath::Min(MinHeight, Heights[Index]);
		MaxHeight = FMath::Max(MaxHeight, Heights[Index]);
		Meters[Index] = FFloat16(Heights[Index] * 0.01f);
	}

	const FString AssetName = FPackageName::GetShortName(TexturePath);
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *(TexturePath + TEXT(".") + AssetName), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (Texture == nullptr)
	{
		UPackage* Package = CreatePackage(*TexturePath);
		Texture = NewObject<UTexture2D>(Package, *AssetName, RF_Public | RF_Standalone);
		FAssetRegistryModule::AssetCreated(Texture);
	}
	Texture->PreEditChange(nullptr);
	Texture->Source.Init(Resolution, Resolution, 1, 1, TSF_R16F, reinterpret_cast<const uint8*>(Meters.GetData()));
	Texture->CompressionSettings = TC_HalfFloat;
	Texture->MipGenSettings = TMGS_NoMipmaps;
	Texture->SRGB = false;
	Texture->Filter = TF_Nearest;
	Texture->AddressX = TA_Clamp;
	Texture->AddressY = TA_Clamp;
	Texture->NeverStream = true;
	Texture->PostEditChange();
	Texture->MarkPackageDirty();

	return FString::Printf(TEXT("ok %s res %d, %.1f cm/px, height %.0f .. %.0f cm, hidden components %d"),
		*TexturePath, Resolution, SizeCm / Resolution, MinHeight, MaxHeight, NumHidden);
}

TArray<float> UROPTopDownHeightEditorLibrary::SampleTopDownHeight(const FString& TexturePath, FVector2D MinCorner, float SizeCm, const TArray<FVector2D>& Points)
{
	TArray<float> Result;
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *(TexturePath + TEXT(".") + FPackageName::GetShortName(TexturePath)));
	TArray64<uint8> Data;
	if (Texture == nullptr || Texture->Source.GetFormat() != TSF_R16F || !Texture->Source.GetMipData(Data, 0))
	{
		return Result;
	}

	const int32 Resolution = Texture->Source.GetSizeX();
	const FFloat16* Meters = reinterpret_cast<const FFloat16*>(Data.GetData());
	Result.Reserve(Points.Num());
	for (const FVector2D& Point : Points)
	{
		const int32 IX = FMath::FloorToInt32((Point.X - MinCorner.X) / SizeCm * Resolution);
		const int32 IY = FMath::FloorToInt32((Point.Y - MinCorner.Y) / SizeCm * Resolution);
		const bool bInside = IX >= 0 && IY >= 0 && IX < Resolution && IY < Resolution;
		Result.Add(bInside ? Meters[IY * Resolution + IX].GetFloat() * 100.0f : -1000000.0f);
	}
	return Result;
}
