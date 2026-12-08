#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SceneTypes.h"
#include "ROPMaterialEditorLibrary.generated.h"

class UMaterial;
class UMaterialExpression;

/**
 * Material graph helpers for editor Python (unreal.ROPMaterialEditorLibrary), 2026-12-01.
 * - Change parameter defaults of an existing material in place (no delete / recreate, so assets that reference it keep
 *   the reference). The FX look-alike materials were rebuilt from scratch for every tweak (~70 s, renderer slots lost).
 * - Clear a material graph completely (MaterialEditingLibrary.delete_all_material_expressions left parameter nodes).
 * - Connect an expression output by index (Python only matches output names, which failed for ParticleColor's alpha).
 */
UCLASS()
class RISEOFPEDITOR_API UROPMaterialEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Sets the default values of scalar / vector parameter nodes by parameter name, then recompiles the material once
	 * and marks it dirty (save it afterwards). Returns a report: changed names and names not found.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Material")
	static FString SetMaterialParameterDefaults(UMaterial* Material, const TMap<FName, float>& Scalars, const TMap<FName, FLinearColor>& Vectors);

	/** Read-only: report "name = value" of every scalar / vector / texture parameter node. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Material")
	static FString DescribeMaterialParameters(UMaterial* Material);

	/** Deletes every expression node of the material (and disconnects the material outputs). Returns the count removed. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Material")
	static int32 ClearMaterialExpressions(UMaterial* Material);

	/**
	 * Connects output FromOutputIndex of From to the input named ToInputName of To (empty = first input; Custom node
	 * inputs use their input name). ParticleColor outputs: 0 RGB, 1 R, 2 G, 3 B, 4 A, 5 RGBA. Returns false if no input matched.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Material")
	static bool ConnectExpressionOutputByIndex(UMaterialExpression* From, int32 FromOutputIndex, UMaterialExpression* To, FName ToInputName);

	/** Connects output FromOutputIndex of From to a material property (Emissive, Opacity, ...). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Material")
	static bool ConnectExpressionOutputToProperty(UMaterial* Material, UMaterialExpression* From, int32 FromOutputIndex, EMaterialProperty Property);
};
