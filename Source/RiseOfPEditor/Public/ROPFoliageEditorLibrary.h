#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPFoliageEditorLibrary.generated.h"

class ULevel;
class UStaticMesh;
class UMaterialInterface;

/** Settings of one foliage type (= one original FoliageInstancedStaticMeshComponent). */
USTRUCT(BlueprintType)
struct FROPFoliageTypeSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	TObjectPtr<UStaticMesh> Mesh = nullptr;

	/** Override materials by slot index; empty entries keep the mesh material. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	TArray<TObjectPtr<UMaterialInterface>> OverrideMaterials;

	/** InstanceStartCullDistance / InstanceEndCullDistance of the original component (0 = none). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	int32 CullStart = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	int32 CullEnd = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	bool bCastShadow = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	bool bReceivesDecals = true;

	/** 0 = use the mesh light map resolution. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	int32 LightMapResolution = 0;

	/** Collision profile name; empty or "Default" keeps the foliage type default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Foliage")
	FName CollisionProfile = NAME_None;
};

/**
 * Editor helpers to rebuild original InstancedFoliageActor content from extracted data (called from editor Python as
 * unreal.ROPFoliageEditorLibrary). Unlike AInstancedFoliageActor::AddInstances (persistent level only, one local type
 * per mesh) every call creates its own local foliage type in the IFA of the given level, so two original components
 * with the same mesh but different settings/materials stay separate.
 */
UCLASS()
class RISEOFPEDITOR_API UROPFoliageEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Adds one foliage type with these world-space instances to the level's InstancedFoliageActor. Returns instances added. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Foliage")
	static int32 AddFoliageInstances(ULevel* Level, const FROPFoliageTypeSettings& Settings, const TArray<FTransform>& Transforms);

	/** Removes every foliage type and instance from the level's InstancedFoliageActor. Returns foliage types removed. */
	UFUNCTION(BlueprintCallable, Category = "ROP|Foliage")
	static int32 ClearLevelFoliage(ULevel* Level);

	/** Number of foliage instances in the level's InstancedFoliageActor (all types). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Foliage")
	static int32 GetLevelFoliageInstanceCount(ULevel* Level);
};
