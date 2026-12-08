#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPSoundImportLibrary.generated.h"

/**
 * Rebuilds original sound assets from the FModel JSON export (2026-11-29, Pino sound notifies). Called from editor
 * Python as unreal.ROPSoundImportLibrary (Scripts/import_sd_assets.py).
 *
 * SoundWaves are imported separately from the FModel .ogg files (Scripts/import_sd_waves.py) - this library only builds
 * the assets that reference them:
 *   SoundCue          node graph from the export array (export 0 = the cue, the nodes follow; nodes link to each other
 *                     by export index "...Cue.<n>"), cue properties (volume, pitch, sound class, attenuation, overrides)
 *   SoundAttenuation  FSoundAttenuationSettings from "Attenuation"
 *   SoundClass        properties + parent / child classes
 *   SoundMix, SoundConcurrency   generic property copy
 * Cooked JSON leaves out properties that equal the class default, so those keep the UE default. Object references
 * {"ObjectPath": "LiesofP/Content/X.N"} become "/Game/X.Name"; referenced SoundClass / SoundMix / SoundAttenuation /
 * SoundConcurrency assets that are not in the list are built too (closure). Other classes (e.g. Resonance plugin
 * settings) are reported and left out.
 */
UCLASS()
class RISEOFPEDITOR_API UROPSoundImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Builds every asset in GamePaths (/Game/SD/...) plus the referenced class / mix / attenuation / concurrency assets,
	 * non-cue assets first. Existing assets are skipped unless bReplaceExisting (then a cue is rebuilt from scratch, other
	 * assets get their properties re-applied). Each asset is saved. Returns the number of assets built; OutReport has one
	 * line per asset.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|SoundImport")
	static int32 ImportFModelSoundAssets(const TArray<FString>& GamePaths, bool bReplaceExisting, FString& OutReport);

	/**
	 * Copies an FModel "Properties" JSON object (text) onto any object, field by field (FModel object references become
	 * /Game paths, "EEnum::X" -> "X"; a failing field does not stop the others). Fields in Skip are left out.
	 * Returns the notes (fields without a property / that could not be set), empty when all were set.
	 * Used for level sound actors (AudioComponent with AttenuationOverrides, AudioVolume settings; 2026-11-30).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|SoundImport")
	static FString ApplyFModelProperties(UObject* Target, const FString& PropertiesJson, const TArray<FString>& Skip);
};
