#include "ROPLandscapeEditorLibrary.h"

#include "Landscape.h"
#include "LandscapeComponent.h"
#include "LandscapeDataAccess.h"
#include "LandscapeEdit.h"
#include "LandscapeEditLayer.h"
#include "LandscapeInfo.h"
#include "LandscapeLayerInfoObject.h"
#include "LandscapeProxy.h"
#include "LandscapeUtils.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"

namespace
{
	FGuid FirstEditLayerGuid(const ALandscape* Landscape)
	{
		const ULandscapeEditLayerBase* Layer = Landscape ? Landscape->GetEditLayerConst(0) : nullptr;
		return Layer ? Layer->GetGuid() : FGuid();
	}

	bool CheckRegion(ALandscape* Landscape, int32 X1, int32 Y1, int32 X2, int32 Y2, ULandscapeInfo*& OutInfo, FString& OutReport)
	{
		OutInfo = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
		if (!OutInfo)
		{
			OutReport = TEXT("no landscape / landscape info");
			return false;
		}
		int32 MinX, MinY, MaxX, MaxY;
		if (!OutInfo->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
		{
			OutReport = TEXT("landscape has no components");
			return false;
		}
		if (X1 > X2 || Y1 > Y2 || X1 < MinX || Y1 < MinY || X2 > MaxX || Y2 > MaxY)
		{
			OutReport = FString::Printf(TEXT("region (%d,%d)-(%d,%d) outside extent (%d,%d)-(%d,%d)"), X1, Y1, X2, Y2, MinX, MinY, MaxX, MaxY);
			return false;
		}
		return true;
	}
}

ALandscape* UROPLandscapeEditorLibrary::CreateLandscape(UWorld* World, FVector Location, FVector Scale, int32 ComponentCountX, int32 ComponentCountY,
	int32 SectionsPerComponent, int32 QuadsPerSection, const TArray<float>& WorldHeightsCm, UMaterialInterface* Material, FString& OutReport)
{
	if (!World || ComponentCountX < 1 || ComponentCountY < 1 || (SectionsPerComponent != 1 && SectionsPerComponent != 2)
		|| !FMath::IsPowerOfTwo(QuadsPerSection + 1) || QuadsPerSection < 7 || QuadsPerSection > 255
		|| Scale.X <= 0.0 || Scale.Y <= 0.0 || Scale.Z <= 0.0)
	{
		OutReport = TEXT("bad arguments (world, component counts, sections 1|2, quads per section 7..255 = 2^n - 1, positive scale)");
		return nullptr;
	}
	const int32 QuadsPerComponent = SectionsPerComponent * QuadsPerSection;
	const int32 SizeX = ComponentCountX * QuadsPerComponent + 1;
	const int32 SizeY = ComponentCountY * QuadsPerComponent + 1;
	if (WorldHeightsCm.Num() != 0 && WorldHeightsCm.Num() != SizeX * SizeY)
	{
		OutReport = FString::Printf(TEXT("height array has %d values, expected %d x %d = %d (or 0)"), WorldHeightsCm.Num(), SizeX, SizeY, SizeX * SizeY);
		return nullptr;
	}

	TArray<uint16> HeightData;
	HeightData.SetNumUninitialized(SizeX * SizeY);
	int32 Clamped = 0;
	for (int32 i = 0; i < HeightData.Num(); ++i)
	{
		const float Local = WorldHeightsCm.Num() ? static_cast<float>((WorldHeightsCm[i] - Location.Z) / Scale.Z) : 0.0f;
		if (FMath::Abs(Local) > 255.9f)
		{
			++Clamped;
		}
		HeightData[i] = LandscapeDataAccess::GetTexHeight(Local);
	}

	TMap<FGuid, TArray<uint16>> HeightDataPerLayers;
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayerDataPerLayers;
	HeightDataPerLayers.Add(FGuid(), MoveTemp(HeightData));
	MaterialLayerDataPerLayers.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	ALandscape* Landscape = World->SpawnActor<ALandscape>(Location, FRotator::ZeroRotator);
	if (!Landscape)
	{
		OutReport = TEXT("SpawnActor<ALandscape> failed");
		return nullptr;
	}
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(Scale);
	Landscape->Import(FGuid::NewGuid(), 0, 0, SizeX - 1, SizeY - 1, SectionsPerComponent, QuadsPerSection, HeightDataPerLayers, TEXT(""),
		MaterialLayerDataPerLayers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	if (ULandscapeInfo* Info = Landscape->GetLandscapeInfo())
	{
		Info->UpdateLayerInfoMap(Landscape);
	}
	Landscape->RegisterAllComponents();
	Landscape->PostEditChange();
	Landscape->MarkPackageDirty();

	OutReport = FString::Printf(TEXT("created %s: %d x %d vertices, %d x %d components (%d sections x %d quads), clamped heights %d"),
		*Landscape->GetName(), SizeX, SizeY, ComponentCountX, ComponentCountY, SectionsPerComponent, QuadsPerSection, Clamped);
	return Landscape;
}

FString UROPLandscapeEditorLibrary::DescribeLandscape(ALandscape* Landscape)
{
	if (!Landscape)
	{
		return TEXT("null landscape");
	}
	FString Out = FString::Printf(TEXT("%s location %s scale %s\n"), *Landscape->GetPathName(), *Landscape->GetActorLocation().ToString(), *Landscape->GetActorScale3D().ToString());
	int32 MinX = 0, MinY = 0, MaxX = 0, MaxY = 0;
	ULandscapeInfo* Info = Landscape->GetLandscapeInfo();
	if (Info && Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY))
	{
		Out += FString::Printf(TEXT("extent (%d,%d)-(%d,%d) = %d x %d vertices\n"), MinX, MinY, MaxX, MaxY, MaxX - MinX + 1, MaxY - MinY + 1);
	}
	Out += FString::Printf(TEXT("components %d, quads per component %d, sections per component %d, quads per section %d\n"),
		Landscape->LandscapeComponents.Num(), Landscape->ComponentSizeQuads, Landscape->NumSubsections, Landscape->SubsectionSizeQuads);
	Out += FString::Printf(TEXT("material %s\n"), Landscape->LandscapeMaterial ? *Landscape->LandscapeMaterial->GetPathName() : TEXT("None"));
	int32 Index = 0;
	for (const ULandscapeEditLayerBase* Layer : Landscape->GetEditLayersConst())
	{
		if (Layer)
		{
			Out += FString::Printf(TEXT("edit layer %d: %s %s\n"), Index, *Layer->GetName().ToString(), *Layer->GetGuid().ToString());
		}
		++Index;
	}
	for (const TPair<FName, FLandscapeTargetLayerSettings>& Pair : Landscape->GetTargetLayers())
	{
		Out += FString::Printf(TEXT("paint layer %s: %s\n"), *Pair.Key.ToString(), Pair.Value.LayerInfoObj ? *Pair.Value.LayerInfoObj->GetPathName() : TEXT("no layer info"));
	}
	return Out;
}

bool UROPLandscapeEditorLibrary::GetLandscapeExtent(ALandscape* Landscape, int32& MinX, int32& MinY, int32& MaxX, int32& MaxY)
{
	MinX = MinY = MaxX = MaxY = 0;
	ULandscapeInfo* Info = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
	return Info && Info->GetLandscapeExtent(MinX, MinY, MaxX, MaxY);
}

TArray<float> UROPLandscapeEditorLibrary::GetHeights(ALandscape* Landscape, int32 X1, int32 Y1, int32 X2, int32 Y2)
{
	TArray<float> Out;
	ULandscapeInfo* Info = nullptr;
	FString Report;
	if (!CheckRegion(Landscape, X1, Y1, X2, Y2, Info, Report))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ROPLandscape] GetHeights: %s"), *Report);
		return Out;
	}
	const int32 W = X2 - X1 + 1, H = Y2 - Y1 + 1;
	TArray<uint16> Data;
	Data.SetNumZeroed(W * H);
	{
		FScopedSetLandscapeEditingLayer Scope(Landscape, FirstEditLayerGuid(Landscape));
		FHeightmapAccessor<false> Accessor(Info);
		Accessor.GetDataFast(X1, Y1, X2, Y2, Data.GetData());
	}
	const double BaseZ = Landscape->GetActorLocation().Z, ScaleZ = Landscape->GetActorScale3D().Z;
	Out.SetNumUninitialized(W * H);
	for (int32 i = 0; i < Out.Num(); ++i)
	{
		Out[i] = static_cast<float>(BaseZ + LandscapeDataAccess::GetLocalHeight(Data[i]) * ScaleZ);
	}
	return Out;
}

bool UROPLandscapeEditorLibrary::SetHeights(ALandscape* Landscape, int32 X1, int32 Y1, int32 X2, int32 Y2, const TArray<float>& WorldHeightsCm, FString& OutReport)
{
	ULandscapeInfo* Info = nullptr;
	if (!CheckRegion(Landscape, X1, Y1, X2, Y2, Info, OutReport))
	{
		return false;
	}
	const int32 W = X2 - X1 + 1, H = Y2 - Y1 + 1;
	if (WorldHeightsCm.Num() != W * H)
	{
		OutReport = FString::Printf(TEXT("height array has %d values, expected %d x %d = %d"), WorldHeightsCm.Num(), W, H, W * H);
		return false;
	}
	const double BaseZ = Landscape->GetActorLocation().Z, ScaleZ = Landscape->GetActorScale3D().Z;
	TArray<uint16> Data;
	Data.SetNumUninitialized(W * H);
	int32 Clamped = 0;
	for (int32 i = 0; i < Data.Num(); ++i)
	{
		const float Local = static_cast<float>((WorldHeightsCm[i] - BaseZ) / ScaleZ);
		if (FMath::Abs(Local) > 255.9f)
		{
			++Clamped;
		}
		Data[i] = LandscapeDataAccess::GetTexHeight(Local);
	}
	Landscape->Modify();
	{
		FScopedSetLandscapeEditingLayer Scope(Landscape, FirstEditLayerGuid(Landscape),
			[Landscape] { Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_Heightmap_All); });
		FHeightmapAccessor<false> Accessor(Info);
		Accessor.SetData(X1, Y1, X2, Y2, Data.GetData());
	}
	Landscape->ForceUpdateLayersContent();
	Landscape->MarkPackageDirty();
	OutReport = FString::Printf(TEXT("wrote %d x %d heights at (%d,%d), clamped %d"), W, H, X1, Y1, Clamped);
	return true;
}

ULandscapeLayerInfoObject* UROPLandscapeEditorLibrary::AddPaintLayer(ALandscape* Landscape, FName LayerName, const FString& LayerInfoAssetPath, FString& OutReport)
{
	ULandscapeInfo* Info = Landscape ? Landscape->GetLandscapeInfo() : nullptr;
	if (!Info || LayerName.IsNone())
	{
		OutReport = TEXT("no landscape / layer name");
		return nullptr;
	}
	ULandscapeLayerInfoObject* LayerInfo = LoadObject<ULandscapeLayerInfoObject>(nullptr, *LayerInfoAssetPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
	bool bCreated = false;
	if (!LayerInfo)
	{
		LayerInfo = UE::Landscape::CreateTargetLayerInfo(LayerName, FPackageName::GetLongPackagePath(LayerInfoAssetPath), FPackageName::GetShortName(LayerInfoAssetPath));
		bCreated = LayerInfo != nullptr;
	}
	if (!LayerInfo)
	{
		OutReport = TEXT("could not load or create the layer info asset ") + LayerInfoAssetPath;
		return nullptr;
	}
	const FLandscapeTargetLayerSettings* Existing = Landscape->GetTargetLayers().Find(LayerName);
	if (Existing && Existing->LayerInfoObj == LayerInfo)
	{
		OutReport = FString::Printf(TEXT("paint layer %s already present (%s)"), *LayerName.ToString(), *LayerInfo->GetPathName());
		return LayerInfo;
	}
	Landscape->Modify();
	Landscape->AddTargetLayer(LayerName, FLandscapeTargetLayerSettings(LayerInfo));
	Info->UpdateLayerInfoMap(Landscape);
	Landscape->MarkPackageDirty();
	OutReport = FString::Printf(TEXT("paint layer %s -> %s%s"), *LayerName.ToString(), *LayerInfo->GetPathName(), bCreated ? TEXT(" (created, save it)") : TEXT(""));
	return LayerInfo;
}

TArray<uint8> UROPLandscapeEditorLibrary::GetLayerWeights(ALandscape* Landscape, FName LayerName, int32 X1, int32 Y1, int32 X2, int32 Y2)
{
	TArray<uint8> Out;
	ULandscapeInfo* Info = nullptr;
	FString Report;
	if (!CheckRegion(Landscape, X1, Y1, X2, Y2, Info, Report))
	{
		UE_LOG(LogTemp, Warning, TEXT("[ROPLandscape] GetLayerWeights: %s"), *Report);
		return Out;
	}
	ULandscapeLayerInfoObject* LayerInfo = Info->GetLayerInfoByName(LayerName);
	if (!LayerInfo)
	{
		UE_LOG(LogTemp, Warning, TEXT("[ROPLandscape] GetLayerWeights: no paint layer %s"), *LayerName.ToString());
		return Out;
	}
	Out.SetNumZeroed((X2 - X1 + 1) * (Y2 - Y1 + 1));
	FScopedSetLandscapeEditingLayer Scope(Landscape, FirstEditLayerGuid(Landscape));
	TAlphamapAccessor<false> Accessor(Info, LayerInfo);
	Accessor.GetDataFast(X1, Y1, X2, Y2, Out.GetData());
	return Out;
}

bool UROPLandscapeEditorLibrary::SetLayerWeights(ALandscape* Landscape, FName LayerName, int32 X1, int32 Y1, int32 X2, int32 Y2, const TArray<uint8>& Weights, FString& OutReport)
{
	ULandscapeInfo* Info = nullptr;
	if (!CheckRegion(Landscape, X1, Y1, X2, Y2, Info, OutReport))
	{
		return false;
	}
	const int32 W = X2 - X1 + 1, H = Y2 - Y1 + 1;
	if (Weights.Num() != W * H)
	{
		OutReport = FString::Printf(TEXT("weight array has %d values, expected %d"), Weights.Num(), W * H);
		return false;
	}
	ULandscapeLayerInfoObject* LayerInfo = Info->GetLayerInfoByName(LayerName);
	if (!LayerInfo)
	{
		OutReport = FString::Printf(TEXT("no paint layer %s (AddPaintLayer first)"), *LayerName.ToString());
		return false;
	}
	Landscape->Modify();
	{
		FScopedSetLandscapeEditingLayer Scope(Landscape, FirstEditLayerGuid(Landscape),
			[Landscape] { Landscape->RequestLayersContentUpdate(ELandscapeLayerUpdateMode::Update_Weightmap_All); });
		TAlphamapAccessor<false> Accessor(Info, LayerInfo);
		Accessor.SetData(X1, Y1, X2, Y2, Weights.GetData(), ELandscapeLayerPaintingRestriction::None);
	}
	Landscape->ForceUpdateLayersContent();
	Landscape->MarkPackageDirty();
	OutReport = FString::Printf(TEXT("wrote %d x %d weights of %s at (%d,%d)"), W, H, *LayerName.ToString(), X1, Y1);
	return true;
}
