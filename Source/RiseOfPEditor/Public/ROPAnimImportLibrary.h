#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPAnimImportLibrary.generated.h"

class UAnimSequence;
class USkeleton;

/**
 * Direct ActorX .psa (umodel export) -> UAnimSequence import, no Blender/FBX step. Called from editor Python as
 * unreal.ROPAnimImportLibrary (Scripts/import_psa.py).
 *
 * umodel psk/psa convention (checked 2026-11-29 against SK_CH_MOB_Arlecchino_P2_01: 516 bones of the psk ref pose vs
 * the umodel glTF / original skeleton, 0.0005 cm / 7e-7): position UE = (x, -y, z), rotation UE = (x, -y, z, w), for
 * every bone including the root. Keys are frame-major: key (FirstRawFrame + f) * NumBones + b.
 */
UCLASS()
class RISEOFPEDITOR_API UROPAnimImportLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Sequences in a psa file: names, raw frame counts and the stored AnimRate. False if the file cannot be read. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static bool GetPsaInfo(const FString& PsaFile, TArray<FString>& OutNames, TArray<int32>& OutFrames, TArray<float>& OutRates,
		TArray<FString>& OutBones);

	/**
	 * Creates (or, with bReplaceExisting, rebuilds) the AnimSequence AssetPath (/Game/.../Name) from one psa sequence.
	 * FrameRate: keys per second (the original NumFrames-1 / SequenceLength; the psa AnimRate is not reliable).
	 * TrackBones: bones that get a track (the original TrackToSkeletonMapTable); empty = every psa bone. umodel writes
	 * identity / zero keys for bones the original sequence has no track for (cape, hair, tongue... driven by physics or
	 * left at the ref pose), so importing them all curls those chains up.
	 * Bones missing from the skeleton are skipped and listed in OutReport. The package is marked dirty, not saved.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static UAnimSequence* ImportPsaSequence(const FString& PsaFile, int32 SequenceIndex, USkeleton* Skeleton, const FString& AssetPath,
		float FrameRate, bool bReplaceExisting, const TArray<FString>& TrackBones, FString& OutReport);

	/**
	 * Additive psa (cooked additive sequences store only the delta to their base pose; umodel writes that delta as if it
	 * were a pose). Rebuilds an absolute pose = delta applied to the skeleton reference pose, so the sequence must then be
	 * set to additive with base pose type RefPose (SetAdditiveSettings(..., BasePoseType 1)): UE recomputes exactly the
	 * original delta, whatever the original base (often the delta of a self-referencing sequence whose absolute pose is lost).
	 * AdditiveType 1 = local space (Rot = D*B, T = D+B, S = D*B), 2 = mesh space rotation offset (mesh rotations
	 * M = D*Mbase, local = Mparent^-1 * M; translations/scale as local). Every psa bone in the skeleton gets a track
	 * (untracked bones = identity delta), TrackBones is ignored for mesh space.
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static UAnimSequence* ImportPsaAdditiveSequence(const FString& PsaFile, int32 SequenceIndex, USkeleton* Skeleton, const FString& AssetPath,
		float FrameRate, bool bReplaceExisting, const TArray<FString>& TrackBones, int32 AdditiveType, FString& OutReport);

	/**
	 * Additive settings in one step (type, base pose type, reference sequence, frame), then one PostEditChange - setting
	 * them one by one from Python re-compresses in between and can crash with an empty RefPoseSeq.
	 * AdditiveType: 0 none, 1 local space, 2 mesh space. BasePoseType: 0 none, 1 ref pose, 2 anim scaled, 3 anim frame,
	 * 4 local anim frame. RefSequence may be null (= the sequence itself for anim frame types).
	 */
	/**
	 * Batch import with the original settings, keeping the folder structure: every .psa under SourcePath (a folder,
	 * recursive, or one .psa file) inside UROPEditorSettings::ExtractGameRoot becomes /Game/<same relative path>.
	 * Settings come from FModelContentRoot/<relative path>.json (AnimSequence: skeleton, NumFrames / SequenceLength ->
	 * frame rate, TrackToSkeletonMapTable -> tracks, root motion, root lock, force root lock, RateScale, additive type ->
	 * delta rebuilt on the ref pose, base pose RefPose). Without that JSON, FallbackSkeleton is used with defaults
	 * (all psa bones, 30 fps) or the file is skipped. Each sequence is saved. Returns the number imported; OutReport
	 * one line per file (also written to Saved/ROPPsaImport/last_report.txt).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static int32 ImportPsaPath(const FString& SourcePath, bool bReplaceExisting, USkeleton* FallbackSkeleton, FString& OutReport);

	/** Register montage slot names on a skeleton (USkeleton::RegisterSlotNode + SetSlotGroupName), then mark it dirty.
	 *  Returns the slots that were newly added. (Python cannot reach the skeleton's slot groups.) */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static TArray<FName> RegisterSkeletonSlots(USkeleton* Skeleton, const TArray<FName>& SlotNames, FName GroupName);

	/** Add a virtual bone Source -> Target and rename it to NewName ("VB " is prepended by the engine). Returns the final name
	 *  (or the existing one when a virtual bone with that name already exists). */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static FName AddVirtualBone(USkeleton* Skeleton, FName SourceBone, FName TargetBone, FName NewName);

	/** Copy the bone translation retargeting modes (Animation / Skeleton / AnimationScaled ...) of an original skeleton onto ours.
	 *  FModelSkeletonJson = the FModel export of the original Skeleton (ReferenceSkeleton bone names + Properties.BoneTree).
	 *  Bones are matched by name (our bone order differs). bApply = false only reports. Returns the report text.
	 *  (The skeleton's BoneTree cannot be changed from Python or the MCP object tools.) */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static FString ApplyBoneRetargetingModesFromFModel(USkeleton* Skeleton, const FString& FModelSkeletonJson, bool bApply);

	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static bool SetAdditiveSettings(UAnimSequence* Sequence, int32 AdditiveType, int32 BasePoseType, UAnimSequence* RefSequence,
		int32 RefFrameIndex);

	/** Moves the horizontal motion of SourceBone (e.g. "Bip001") into the skeleton root bone track, frame by frame,
	 *  so that root motion can carry the capsule. The pose on screen does not change: SourceBone's local translation is
	 *  recomputed so its component-space position stays the same. Root rotation and height are kept (bIncludeZ moves Z too).
	 *  Bones between the root and SourceBone without a track use the reference pose.
	 *  (2026-12-09: AS_Pino_Downed_F/B moved only Bip001 1.3-1.7 m, Root stayed at 0 -> root motion had nothing to move.)
	 *  Does not save. Returns false and fills OutReport on failure. */
	UFUNCTION(BlueprintCallable, Category = "ROP|AnimImport")
	static bool BakeBoneMotionToRoot(UAnimSequence* Sequence, FName SourceBone, bool bIncludeZ, FString& OutReport);

private:
	/** Times of the notifies (start, duration) and authored sync markers already on a sequence.
	 *  Replacing the bone data resets the data model; the length passes through 0 and the engine clamps every notify to
	 *  the end (2026-12-16: 380 Pino PlaySound/FootStep notifies ended up at the last frame). Taken before the reset,
	 *  put back after it. */
	struct FTimingSnapshot
	{
		TArray<FVector2f> NotifyTimes;
		TArray<float> SyncMarkerTimes;
	};
	static FTimingSnapshot CaptureTiming(const UAnimSequence* Sequence);
	static void RestoreTiming(UAnimSequence* Sequence, const FTimingSnapshot& Snapshot);
};
