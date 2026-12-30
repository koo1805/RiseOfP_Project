#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPMontageImportLibrary.generated.h"

/**
 * Rebuilds original AnimMontages from the FModel JSON export (2026-11-30, Arlecchino montages). Called from editor Python
 * as unreal.ROPMontageImportLibrary (Scripts/import_fmodel_montages.py).
 *
 * Per montage (/Game path = original path, JSON = <FModelContentRoot>/<path>.json):
 *   - skeleton = the skeleton of the first segment's animation in this project (all segments must exist)
 *   - SlotAnimTracks: slot names, segments (animation, StartPos, AnimStartTime/EndTime, AnimPlayRate, LoopingCount)
 *   - CompositeSections (name, time, next section), SequenceLength, BlendIn/BlendOut time, BlendOutTriggerTime,
 *     bEnableAutoBlendOut (cooked JSON leaves out values equal to the class default -> UE default)
 *   - notify track names (original AnimNotifyTracks)
 *   - sound notifies only: original LAnimNotify_PlaySound (game C++) and engine AnimNotify_PlaySound become engine
 *     UAnimNotify_PlaySound (Sound, VolumeMultiplier, PitchMultiplier, bFollow, AttachName) at the original montage time
 *     (LinkValue), track and trigger offset. Other notify classes are counted in the report and left out.
 * Existing montages are skipped unless bReplaceExisting (then rebuilt in place). Each montage is saved.
 */
UCLASS()
class RISEOFPEDITOR_API UROPMontageImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Returns the number of montages built; OutReport has one line per montage plus the skipped notify classes.
	 * ExcludeNotifyTracks: sound notifies on these original notify tracks are left out (Pino: H_Level_2..4 humanity-level
	 * voices, CH_HelpMate_Exile). The tracks themselves are kept. */
	UFUNCTION(BlueprintCallable, Category = "ROP|MontageImport")
	static int32 ImportFModelMontages(const TArray<FString>& GamePaths, bool bReplaceExisting, const TArray<FString>& ExcludeNotifyTracks, FString& OutReport);

	/** Puts the original segment times (StartPos, AnimStartTime/EndTime, AnimPlayRate, LoopingCount), section times and
	 *  SequenceLength back on an existing montage, keeping everything else (notifies, tracks, warping, ...).
	 *  2026-12-16: umodel psa dropped the last frame of some animations; montages built on them got segments cut by one
	 *  frame (e.g. MT_BoneTranform_Skill_02_Start 7.283 s instead of 7.333 s) and notifies running to the old end were cut.
	 *  Notify start/duration are kept; a notify that ended at the old end is lengthened to its original duration (original
	 *  notify starting within 5 ms). Segment / slot counts must match the original, otherwise nothing is changed.
	 *  bApply false = report only. Does not save. Returns one report line ("same", "fixed ...", "skip ..."). */
	UFUNCTION(BlueprintCallable, Category = "ROP|MontageImport")
	static FString SyncMontageSegmentsFromFModel(UAnimMontage* Montage, bool bApply);

	/** Appends a section that keeps playing AnimStart..AnimEnd of the first slot's last animation LoopCount times (e.g. holding a
	 *  pose for a wait whose length is only known at runtime). The new section is not linked: nothing plays it until code sets it
	 *  as the next section. Existing segments, sections and notifies are untouched. Does nothing if the section exists.
	 *  Does not save. Returns one report line. */
	UFUNCTION(BlueprintCallable, Category = "ROP|MontageImport")
	static FString AppendHoldSection(UAnimMontage* Montage, FName SectionName, float AnimStart, float AnimEnd, int32 LoopCount);

private:
	/** Properties object of the AnimMontage export in the FModel JSON of this /Game path (null + OutError if missing). */
	static TSharedPtr<class FJsonObject> LoadFModelMontageProperties(const FString& GamePath, FString& OutError);
};
