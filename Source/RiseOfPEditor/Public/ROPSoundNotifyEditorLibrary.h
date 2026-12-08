#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "ROPSoundNotifyEditorLibrary.generated.h"

class UAnimSequenceBase;

/**
 * Sound notify conversion for editor Python (unreal.ROPSoundNotifyEditorLibrary), 2026-12-08.
 * Python cannot replace the notify object inside FAnimNotifyEvent, so the swap is done here.
 */
UCLASS()
class RISEOFPEDITOR_API UROPSoundNotifyEditorLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Replace every engine AnimNotify_PlaySound (exact class) on the animation with UROPAnimNotify_PlaySound in place
	 * (same track, time, trigger settings; Sound, VolumeMultiplier, PitchMultiplier, bFollow, AttachName copied).
	 * Original voice notifies (LAnimNotify_PlaySound) are given as parallel arrays (time, sound asset name, EventName, LeaveDelay);
	 * a converted notify whose sound matches and whose time is within 0.005 s gets that EventName / LeaveDelay.
	 * Already converted ROP notifies are updated with the matching EventName / LeaveDelay only.
	 * bApply false = report only. Returns a report; the asset is marked dirty (save it yourself).
	 */
	UFUNCTION(BlueprintCallable, Category = "ROP|Anim Notify")
	static FString ConvertPlaySoundNotifies(UAnimSequenceBase* Anim, const TArray<float>& EventTimes, const TArray<FString>& EventSounds,
		const TArray<FName>& EventNames, const TArray<float>& LeaveDelays, bool bApply);
};
