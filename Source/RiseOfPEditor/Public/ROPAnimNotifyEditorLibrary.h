#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPAnimNotifyEditorLibrary.generated.h"

class UAnimSequenceBase;

/**
 * Notify inspection / repair for editor Python (unreal.ROPAnimNotifyEditorLibrary), 2026-12-01.
 * Python cannot read FAnimNotifyEvent.TrackIndex and AnimationLibrary.get_animation_notify_track_names() de-duplicates
 * names (AddUnique), so montages with many tracks of the same name (22 x "FX", 7 x "SD") cannot be checked from Python.
 */
UCLASS()
class RISEOFPEDITOR_API UROPAnimNotifyEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Report: every notify track (index, name) and every notify (track index, time, duration, class, sound/template). */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString DescribeNotifies(UAnimSequenceBase* Anim);

	/**
	 * Compares the notifies with the original FModel JSON of the same animation (JsonPath) and, if bApply, makes them
	 * match: notify tracks = the original track list (names, order, duplicates), each notify matched to an original
	 * notify (same sound / Niagara template name, or same class family without an asset, nearest time within 0.02 s)
	 * gets the original track index, time (LinkValue), duration and trigger offsets. Unmatched notifies keep their time
	 * (track index clamped). Marks the asset dirty (save it afterwards). Returns the report (differences / changes).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString SyncNotifiesWithFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply);

	/**
	 * Niagara notifies from the original FModel JSON (LAnimNotify_PlayNiagaraEffect / LAnimNotifyState_TimedNiagaraEffect)
	 * -> UROPAnimNotify_PlayNiagaraEffect / UROPAnimNotifyState_TimedNiagaraEffect with every original field (template,
	 * socket, offsets, Attached/bAttached, bDestroyAtEnd, ApplyVariableFloat/Vector3, UseAbsoluteRotation, Enabled, weapon
	 * lists), original track index, LinkValue time, duration and trigger offsets. Only systems that exist in the project.
	 * bApply: first removes every existing Niagara notify (engine or ROP classes), so re-running gives the same result.
	 * The notify tracks must already match the original (run SyncNotifiesWithFModel first). Marks dirty (save afterwards).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString ImportNiagaraNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply);

	/**
	 * Ground-surface FX notifies from the original FModel JSON (LAnimNotify_PlayTimedGroundSkillFx, a notify state) ->
	 * UROPAnimNotifyState_TimedGroundSkillFx: FXList (surface -> Niagara + scalar / vector2 / vector3 user parameters),
	 * SocketName, Offset, UseAbsoluteRotation, bApplyOffsetAfterFindGround, bRealTimeGround, Enabled, original track,
	 * time and duration. A notify is added when at least one of its FXList systems exists in the project (missing ones
	 * stay empty). The sound fields are not imported. bApply: removes the existing ROP ground notifies first.
	 * The notify tracks must already match the original. Marks dirty (save afterwards).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString ImportGroundFxNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply);

	/**
	 * Weapon trail + loop sound notify states from the original FModel JSON (2026-12-03):
	 * LAnimNotifyState_CommonTrail -> UROPAnimNotifyState_CommonTrail (MeshSelectionType, TrailList; the original cascade
	 * ParticleSystem path is loaded as a Niagara system of the same path, entries that do not exist are dropped),
	 * LAnimNotifyState_PlayLoopSound -> UROPAnimNotifyState_PlayLoopSound (Sound, volume, pitch, bFollow, AttachName,
	 * FadeIn / FadeOut, bPlayFadeInWhenAttached, weapon lists). Original track, time, duration. A notify whose asset is not
	 * in the project is skipped. bApply: removes the existing ROP notifies of these two classes first.
	 * The notify tracks must already match the original. Marks dirty (save afterwards).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString ImportTrailAndLoopSoundNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply);

    /**
     * Hit check notifies from the original FModel JSON (2026-12-17):
     * LAnimNotify_HitCheck -> UROPAnimNotifyState_HitCheck (ShapeInfo: socket, shape, size, offsets, sweep, multi-hit),
     * LAnimNotifyState_WeaponHitCheck -> UROPANS_WeaponHitCheck (attach point, repulse, multi-hit). Original track, time, duration.
     * Hit data (SkillHitRowName, HitGroup, HitPriority): the notify's HitIndexInfoOverride, otherwise skill code
     * (Info.SkillCodeNameOverride, otherwise SkillInfo._anim_name == animation name) + HitIndex -> HitIndexInfo.json
     * (read once from UROPEditorSettings::FModelContentRoot). Not found -> the notify is not added (reported as NO ROW):
     * the original gave no damage there, but our runtime would apply ratio 1.0 to an empty row.
     * Disabled originals are skipped. Body-weapon-destroyed alternative shapes are not imported (count reported).
     * bApply: removes every existing ROP hit check notify first, so re-running gives the same result.
     * The original notify tracks must appear in our tracks in the same order (extra tracks before / after are allowed,
     * original track i -> our track offset + i); otherwise skipped (run SyncNotifiesWithFModel first). Marks dirty (save afterwards).
     */
    UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
    static FString ImportHitCheckNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply);

	/**
	 * One-shot FX & FModel inspector for an AnimMontage/AnimSequenceBase:
	 * Dumps sequence length, slot segments, current UE notifies, FModel original FX/Trail/Ground/Projectile/MaterialVarying/PlayRate notifies,
	 * every referenced NiagaraSystem (UE live emitters/materials/user params vs FModel original emitters/meshes/materials),
	 * and every referenced StaticMesh with exact cm bounding-box dimensions (or MISSING_IN_UE).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString InspectMontageFxFull(
		const FString& MontagePath,
		const FString& FModelContentRoot = TEXT("Z:/GameExtract/LiesOfP/FModel/Output/Exports/LiesofP/Content/"));
};
