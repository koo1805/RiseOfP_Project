#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPNiagaraEditorLibrary.generated.h"

class UNiagaraSystem;
class UNiagaraComponent;

/**
 * Niagara renderer binding helpers for editor Python (unreal.ROPNiagaraEditorLibrary).
 * The ribbon renderer's RibbonIdBinding cannot be changed from Python (property not reflected for the Python wrapper)
 * and the MCP Niagara toolset only overwrites the struct fields, which leaves RootName/cached data-set variable stale and
 * crashed the editor on spawn (RibbonIDParamDataSetOffset == INDEX_NONE, 2026-12-01). These functions go through
 * FNiagaraVariableAttributeBinding::SetValue + PreEditChange/PostEditChangeProperty, the same path the editor's
 * binding drop-down uses (FNiagaraVariableAttributeBindingCustomization::ChangeSource).
 */
UCLASS()
class RISEOFPEDITOR_API UROPNiagaraEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Switches an emitter to GPU simulation with fixed bounds (cm; world-space emitters: relative to the component). Recompiles, marks dirty. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString SetEmitterGpuFixedBounds(UNiagaraSystem* System, FName EmitterName, FVector BoundsMin, FVector BoundsMax);

	/**
	 * Sets the Ribbon ID binding of every ribbon renderer of the emitter to AttributeName (full name, e.g.
	 * "Particles.RibbonIndex"; an int32 or NiagaraID particle attribute written by the emitter), recompiles the system
	 * and marks the package dirty (save it afterwards). Returns a report line per renderer (binding name, type, found).
	 * bInt32 = attribute type (true: int32, false: NiagaraID). SetValue alone keeps the old type, so the type is set first.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString SetRibbonIdBinding(UNiagaraSystem* System, FName EmitterName, FName AttributeName, bool bInt32 = true);

	/** Read-only: report of the Ribbon ID / Link Order bindings of the emitter's ribbon renderers. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString DescribeRibbonBindings(UNiagaraSystem* System, FName EmitterName);

	/**
	 * Debug: writes every particle attribute of a running CPU emitter (float / int32 / half components, e.g.
	 * Particles.Position.x, Particles.RibbonIndex) of the component's live system instance to CsvPath, one row per
	 * particle. Use it on a component in the Simulate/PIE world. Returns a short report (particle and column count).
	 * GPU emitters are skipped (their data is not on the game thread).
	 */
	/**
	 * Sets default values of existing User parameters in one call (names with or without "User."; floats and
	 * colors). No recompile; marks the system dirty (save it afterwards). Returns changed / not found names.
	 * If the system is open in the Niagara editor, close it first (the editor's copy may overwrite these values).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString SetUserParameters(UNiagaraSystem* System, const TMap<FString, float>& Floats, const TMap<FString, FLinearColor>& Colors);

	/** Read-only: "User.X (type) = value" of every User parameter (float, int, bool, vector, color; others by type). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString DescribeUserParameters(UNiagaraSystem* System);

	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString DumpParticleData(UNiagaraComponent* Component, FName EmitterName, const FString& CsvPath);

	/** Blocks until GShaderCompilingManager finishes all pending async shader compilations. Returns JSON {"waited": bool, "elapsed_ms": int}. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString WaitForShaderCompilation();

	/** Resolves a short asset name (e.g. "MI_ROP_BloodTrail_06") or package path via AssetRegistry under /Game. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString ResolveAssetPath(const FString& NameOrPath, const FString& ExpectedClassName = TEXT(""));

	/**
	 * Batch declarative Niagara builder/patcher using one shared FNiagaraExternalEditContext per system.
	 * Creates or updates multiple systems, emitters, SetParameters HLSL expressions, renderers, and RibbonId bindings,
	 * compiles once per system, checks out in Perforce, and saves packages.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Niagara")
	static FString BuildOrPatchSystemsFromJson(const FString& SpecJson);
};
