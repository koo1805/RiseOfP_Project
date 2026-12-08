#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPVertexColorEditorLibrary.generated.h"

class UStaticMeshComponent;

/**
 * Per-component painted vertex colors (StaticMeshComponent LODData[0].OverrideVertexColors) - the same data the editor
 * Mesh Paint tool writes and the original cooked levels store, so no mesh copies are needed. UE 5.8 Python has no
 * setter for this; called from editor Python as unreal.ROPVertexColorEditorLibrary (Scripts/apply_vertex_colors_comp.py).
 */
UCLASS()
class RISEOFPEDITOR_API UROPVertexColorEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Paints LOD0 of the component. The original colors come per original render vertex (SourcePositions in mesh local
	 * space, same count as SourceColors); every LOD0 render vertex of the component's mesh takes the color of the nearest
	 * source vertex within Tolerance (cm). Vertices without a match stay white. Returns the number of LOD0 vertices
	 * painted (-1 on bad input); OutUnmatched = vertices without a source within Tolerance.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|VertexColor")
	static int32 SetVertexColorsByPosition(UStaticMeshComponent* Component, const TArray<FVector>& SourcePositions,
		const TArray<FColor>& SourceColors, float Tolerance, int32& OutUnmatched);

	/** Paints LOD0 with colors already in the mesh's LOD0 render vertex order (count must match). */
	UFUNCTION(BlueprintCallable, Category = "ROP|VertexColor")
	static bool SetVertexColorsDirect(UStaticMeshComponent* Component, const TArray<FColor>& Colors);

	/** Removes the painted vertex colors of every LOD of the component. */
	UFUNCTION(BlueprintCallable, Category = "ROP|VertexColor")
	static bool ClearVertexColors(UStaticMeshComponent* Component);

	/** True if LOD0 of the component has painted vertex colors. */
	UFUNCTION(BlueprintCallable, Category = "ROP|VertexColor")
	static bool HasVertexColors(UStaticMeshComponent* Component);

	/** LOD0 render vertex count of the component's mesh (0 if none). */
	UFUNCTION(BlueprintCallable, Category = "ROP|VertexColor")
	static int32 GetLOD0VertexCount(UStaticMeshComponent* Component);
};
