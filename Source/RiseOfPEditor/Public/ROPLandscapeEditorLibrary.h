#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPLandscapeEditorLibrary.generated.h"

class ALandscape;
class UMaterialInterface;
class ULandscapeLayerInfoObject;

/**
 * Landscape creation / height / paint-layer access for editor Python (unreal.ROPLandscapeEditorLibrary), 2026-12-01.
 * The engine exposes no scripted way to create a landscape or to write heights; this wraps the same calls the Landscape
 * mode uses (ALandscape::Import, FHeightmapAccessor / TAlphamapAccessor inside FScopedSetLandscapeEditingLayer).
 *
 * Coordinates: landscape vertex indices (X, Y), 0-based from the landscape origin corner; ranges are inclusive.
 * World position of vertex (X, Y) = actor location + (X * scale.X, Y * scale.Y). Heights are WORLD Z in cm, arrays are
 * row-major (index = (Y - Y1) * (X2 - X1 + 1) + (X - X1)). Local edits (flatten, smooth, carve a path) are done in
 * Python: GetHeights -> change -> SetHeights.
 */
UCLASS()
class RISEOFPEDITOR_API UROPLandscapeEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Spawns a landscape in the current level of World. Vertex count = ComponentCount * SectionsPerComponent * QuadsPerSection + 1
	 * per axis (QuadsPerSection: 7, 15, 31, 63, 127 or 255; SectionsPerComponent: 1 or 2). Location = world position of
	 * vertex (0, 0); Scale.XY = cm per quad, Scale.Z 100 gives a +-256 m height range around Location.Z.
	 * WorldHeightsCm: vertex count X * Y values, or empty for a flat landscape. Returns null (and a reason) on bad input.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static ALandscape* CreateLandscape(UWorld* World, FVector Location, FVector Scale, int32 ComponentCountX, int32 ComponentCountY,
		int32 SectionsPerComponent, int32 QuadsPerSection, const TArray<float>& WorldHeightsCm, UMaterialInterface* Material, FString& OutReport);

	/** Read-only report: vertex extent, transform, component layout, material, edit layers, paint layers. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static FString DescribeLandscape(ALandscape* Landscape);

	/** Vertex extent (inclusive). False if the landscape has no components. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static bool GetLandscapeExtent(ALandscape* Landscape, int32& MinX, int32& MinY, int32& MaxX, int32& MaxY);

	/** World heights (cm) of the region as stored in the first edit layer (what SetHeights wrote; other edit layers are not included). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static TArray<float> GetHeights(ALandscape* Landscape, int32 X1, int32 Y1, int32 X2, int32 Y2);

	/** Writes world heights (cm) into the first edit layer and updates the merged landscape + collision. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static bool SetHeights(ALandscape* Landscape, int32 X1, int32 Y1, int32 X2, int32 Y2, const TArray<float>& WorldHeightsCm, FString& OutReport);

	/**
	 * Makes sure the landscape has a paint layer called LayerName (must match a layer name of the landscape material).
	 * Uses the layer info asset at LayerInfoAssetPath (/Game/.../Name) if it exists, otherwise creates it there.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static ULandscapeLayerInfoObject* AddPaintLayer(ALandscape* Landscape, FName LayerName, const FString& LayerInfoAssetPath, FString& OutReport);

	/** Paint-layer weights 0..255 of the region (first edit layer). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static TArray<uint8> GetLayerWeights(ALandscape* Landscape, FName LayerName, int32 X1, int32 Y1, int32 X2, int32 Y2);

	/** Writes paint-layer weights 0..255 into the first edit layer (weight-blended layers are renormalised by the engine). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Landscape")
	static bool SetLayerWeights(ALandscape* Landscape, FName LayerName, int32 X1, int32 Y1, int32 X2, int32 Y2, const TArray<uint8>& Weights, FString& OutReport);
};
