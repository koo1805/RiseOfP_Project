#include "ROPSoundNotifyEditorLibrary.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/AnimNotifies/AnimNotify_PlaySound.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimNotify/ROPAnimNotify_PlaySound.h"

FString UROPSoundNotifyEditorLibrary::ConvertPlaySoundNotifies(UAnimSequenceBase* Anim, const TArray<float>& EventTimes, const TArray<FString>& EventSounds,
	const TArray<FName>& EventNames, const TArray<float>& LeaveDelays, bool bApply)
{
	if (!Anim)
	{
		return TEXT("no animation");
	}
	const int32 NumEvents = FMath::Min(FMath::Min(EventTimes.Num(), EventSounds.Num()), FMath::Min(EventNames.Num(), LeaveDelays.Num()));

	FString R = Anim->GetName() + TEXT("\n");
	int32 Converted = 0, Updated = 0, Named = 0;

	if (bApply)
	{
		Anim->Modify();
	}

	for (FAnimNotifyEvent& E : Anim->Notifies)
	{
		UAnimNotify_PlaySound* Old = Cast<UAnimNotify_PlaySound>(E.Notify);
		if (!Old)
		{
			continue;
		}

		const float Time = E.GetTriggerTime();
		const FString SoundName = Old->Sound ? Old->Sound->GetName() : FString();

		/* 원작 음성 노티파이와 짝짓기 (같은 소리, 0.005 s 안) */
		FName EventName = NAME_None;
		float LeaveDelay = 0.f;
		for (int32 i = 0; i < NumEvents; ++i)
		{
			if (EventSounds[i] == SoundName && FMath::Abs(EventTimes[i] - Time) < 0.005f)
			{
				EventName = EventNames[i];
				LeaveDelay = LeaveDelays[i];
				break;
			}
		}

		UROPAnimNotify_PlaySound* Rop = Cast<UROPAnimNotify_PlaySound>(Old);
		const bool bExact = Old->GetClass() == UAnimNotify_PlaySound::StaticClass();
		if (!bExact && !Rop)
		{
			continue; /* 다른 하위 클래스는 건드리지 않음 */
		}

		R += FString::Printf(TEXT("  %.3f %s %s%s\n"), Time, *SoundName, bExact ? TEXT("convert") : TEXT("update"),
			EventName.IsNone() ? TEXT("") : *FString::Printf(TEXT("  event %s leave %.1f"), *EventName.ToString(), LeaveDelay));
		if (!EventName.IsNone())
		{
			++Named;
		}

		if (!bApply)
		{
			bExact ? ++Converted : ++Updated;
			continue;
		}

		if (bExact)
		{
			UROPAnimNotify_PlaySound* New = NewObject<UROPAnimNotify_PlaySound>(Anim, NAME_None, RF_Transactional);
			New->Sound = Old->Sound;
			New->VolumeMultiplier = Old->VolumeMultiplier;
			New->PitchMultiplier = Old->PitchMultiplier;
			New->bFollow = Old->bFollow;
			New->AttachName = Old->AttachName;
			New->EventName = EventName;
			New->LeaveDelay = LeaveDelay;
			E.Notify = New;
			++Converted;
		}
		else
		{
			Rop->Modify();
			Rop->EventName = EventName;
			Rop->LeaveDelay = LeaveDelay;
			++Updated;
		}
	}

	if (bApply && (Converted || Updated))
	{
		Anim->RefreshCacheData();
		Anim->MarkPackageDirty();
	}

	R += FString::Printf(TEXT("  converted %d, updated %d, with event name %d%s\n"), Converted, Updated, Named, bApply ? TEXT("") : TEXT(" (dry)"));
	return R;
}
