#include "ROPAnimNotifyEditorLibrary.h"

#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/AnimSequenceBase.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace ROPNotify
{
	UObject* NotifyObject(const FAnimNotifyEvent& E)
	{
		return E.Notify ? static_cast<UObject*>(E.Notify) : static_cast<UObject*>(E.NotifyStateClass);
	}

	// "PlaySound", "TimedNiagaraEffect", "FootStep", ... from our class names and the original (L-prefixed) ones
	FString Family(const FString& ClassName)
	{
		FString S = ClassName;
		S.RemoveFromEnd(TEXT("_C"));
		for (const TCHAR* P : { TEXT("LAnimNotifyState_"), TEXT("LAnimNotify_"), TEXT("ROPAnimNotifyState_"), TEXT("ROPAnimNotify_"),
				 TEXT("AnimNotifyState_"), TEXT("AnimNotify_") })
		{
			if (S.RemoveFromStart(P))
			{
				break;
			}
		}
		return S;
	}

	// Sound / Template asset short name of our notify object (reflection, no module includes needed)
	FString AssetOf(const UObject* O)
	{
		if (!O)
		{
			return FString();
		}
		for (const TCHAR* Prop : { TEXT("Sound"), TEXT("Template") })
		{
			if (const FObjectPropertyBase* P = CastField<FObjectPropertyBase>(O->GetClass()->FindPropertyByName(Prop)))
			{
				const UObject* V = P->GetObjectPropertyValue_InContainer(O);
				return V ? V->GetName() : FString();
			}
		}
		return FString();
	}

	// attach point of our notify: AttachName (PlaySound) / SocketName (Niagara); "" when none
	FString AttachOf(const UObject* O)
	{
		if (!O)
		{
			return FString();
		}
		for (const TCHAR* Prop : { TEXT("AttachName"), TEXT("SocketName") })
		{
			if (const FNameProperty* P = CastField<FNameProperty>(O->GetClass()->FindPropertyByName(Prop)))
			{
				const FName V = P->GetPropertyValue_InContainer(O);
				return V.IsNone() ? FString() : V.ToString();
			}
		}
		return FString();
	}

	// "Type'Path.Name'" / "Type'Outer:Name'" -> Name
	FString ShortRef(const TSharedPtr<FJsonObject>& Ref)
	{
		FString N;
		if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectName"), N))
		{
			return FString();
		}
		int32 Q = INDEX_NONE;
		if (N.FindChar(TEXT('\''), Q))
		{
			N = N.Mid(Q + 1);
			N.RemoveFromEnd(TEXT("'"));
		}
		int32 Cut = FMath::Max(N.Find(TEXT("."), ESearchCase::IgnoreCase, ESearchDir::FromEnd), N.Find(TEXT(":"), ESearchCase::IgnoreCase, ESearchDir::FromEnd));
		return Cut >= 0 ? N.Mid(Cut + 1) : N;
	}

	FString TypeOfRef(const TSharedPtr<FJsonObject>& Ref)
	{
		FString N;
		if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectName"), N))
		{
			return FString();
		}
		int32 Q = INDEX_NONE;
		return N.FindChar(TEXT('\''), Q) ? N.Left(Q) : FString();
	}

	struct FOrig
	{
		int32 Track = 0;
		int32 Slot = 0;
		double Time = 0, Duration = 0, TrigOff = 0, EndTrigOff = 0;
		FString Family, Asset, Attach;
		bool bUsed = false;
	};

	double Num(const TSharedPtr<FJsonObject>& O, const TCHAR* F, double Def = 0)
	{
		double V = Def;
		return (O.IsValid() && O->TryGetNumberField(F, V)) ? V : Def;
	}
}

FString UROPAnimNotifyEditorLibrary::DescribeNotifies(UAnimSequenceBase* Anim)
{
	using namespace ROPNotify;
	if (!Anim)
	{
		return TEXT("no animation");
	}
	FString R = FString::Printf(TEXT("%s: %d tracks, %d notifies\n"), *Anim->GetPathName(), Anim->AnimNotifyTracks.Num(), Anim->Notifies.Num());
	for (int32 i = 0; i < Anim->AnimNotifyTracks.Num(); ++i)
	{
		R += FString::Printf(TEXT("  track %d = %s\n"), i, *Anim->AnimNotifyTracks[i].TrackName.ToString());
	}
	for (int32 i = 0; i < Anim->Notifies.Num(); ++i)
	{
		const FAnimNotifyEvent& E = Anim->Notifies[i];
		const UObject* O = NotifyObject(E);
		const FString TN = Anim->AnimNotifyTracks.IsValidIndex(E.TrackIndex) ? Anim->AnimNotifyTracks[E.TrackIndex].TrackName.ToString() : TEXT("?");
		R += FString::Printf(TEXT("  %2d track %d(%s) t=%.6f dur=%.6f %s %s\n"), i, E.TrackIndex, *TN, E.GetTime(), E.GetDuration(),
			O ? *O->GetClass()->GetName() : TEXT("None"), *AssetOf(O));
	}
	return R;
}

FString UROPAnimNotifyEditorLibrary::SyncNotifiesWithFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply)
{
	using namespace ROPNotify;
	if (!Anim)
	{
		return TEXT("no animation");
	}
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *JsonPath))
	{
		return TEXT("cannot read ") + JsonPath;
	}
	TArray<TSharedPtr<FJsonValue>> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
	{
		return TEXT("bad json ") + JsonPath;
	}
	TMap<FString, TSharedPtr<FJsonObject>> ByName;
	TSharedPtr<FJsonObject> Main;
	for (const TSharedPtr<FJsonValue>& V : Root)
	{
		const TSharedPtr<FJsonObject> O = V->AsObject();
		FString Type, Name;
		O->TryGetStringField(TEXT("Type"), Type);
		O->TryGetStringField(TEXT("Name"), Name);
		ByName.Add(Name, O);
		if (!Main.IsValid() && (Type == TEXT("AnimMontage") || Type == TEXT("AnimSequence") || Type == TEXT("AnimComposite")))
		{
			Main = O;
		}
	}
	const TSharedPtr<FJsonObject>* PP = nullptr;
	if (!Main.IsValid() || !Main->TryGetObjectField(TEXT("Properties"), PP))
	{
		return TEXT("no animation export in ") + JsonPath;
	}
	const TSharedPtr<FJsonObject> P = *PP;

	TArray<FName> Tracks;
	const TArray<TSharedPtr<FJsonValue>>* TA = nullptr;
	if (P->TryGetArrayField(TEXT("AnimNotifyTracks"), TA))
	{
		for (const TSharedPtr<FJsonValue>& T : *TA)
		{
			FString N;
			T->AsObject()->TryGetStringField(TEXT("TrackName"), N);
			Tracks.Add(FName(N));
		}
	}
	TArray<FOrig> Orig;
	const TArray<TSharedPtr<FJsonValue>>* NA = nullptr;
	if (P->TryGetArrayField(TEXT("Notifies"), NA))
	{
		for (const TSharedPtr<FJsonValue>& NV : *NA)
		{
			const TSharedPtr<FJsonObject> NO = NV->AsObject();
			const TSharedPtr<FJsonObject>* Ref = nullptr;
			if (!NO->TryGetObjectField(TEXT("Notify"), Ref) || !(*Ref).IsValid() || TypeOfRef(*Ref).IsEmpty())
			{
				if (!NO->TryGetObjectField(TEXT("NotifyStateClass"), Ref))
				{
					Ref = nullptr;
				}
			}
			FOrig O;
			O.Track = (int32)Num(NO, TEXT("TrackIndex"));
			O.Slot = (int32)Num(NO, TEXT("SlotIndex"));
			O.Time = Num(NO, TEXT("LinkValue"));
			O.Duration = Num(NO, TEXT("Duration"));
			O.TrigOff = Num(NO, TEXT("TriggerTimeOffset"));
			O.EndTrigOff = Num(NO, TEXT("EndTriggerTimeOffset"));
			if (Ref && (*Ref).IsValid())
			{
				O.Family = Family(TypeOfRef(*Ref));
				if (const TSharedPtr<FJsonObject>* Exp = ByName.Find(ShortRef(*Ref)))
				{
					const TSharedPtr<FJsonObject>* EP = nullptr;
					if ((*Exp)->TryGetObjectField(TEXT("Properties"), EP))
					{
						const TSharedPtr<FJsonObject>* AR = nullptr;
						if ((*EP)->TryGetObjectField(TEXT("Sound"), AR) || (*EP)->TryGetObjectField(TEXT("Template"), AR))
						{
							O.Asset = ShortRef(*AR);
						}
						FString At;
						if (((*EP)->TryGetStringField(TEXT("AttachName"), At) || (*EP)->TryGetStringField(TEXT("SocketName"), At)) && At != TEXT("None"))
						{
							O.Attach = At;
						}
					}
				}
			}
			Orig.Add(O);
		}
	}

	FString R = FString::Printf(TEXT("%s: ours %d tracks / %d notifies, original %d tracks / %d notifies%s\n"), *Anim->GetName(),
		Anim->AnimNotifyTracks.Num(), Anim->Notifies.Num(), Tracks.Num(), Orig.Num(), bApply ? TEXT(" (apply)") : TEXT(" (dry)"));
	bool bTracksDiffer = Tracks.Num() != Anim->AnimNotifyTracks.Num();
	for (int32 i = 0; !bTracksDiffer && i < Tracks.Num(); ++i)
	{
		bTracksDiffer = Tracks[i] != Anim->AnimNotifyTracks[i].TrackName;
	}
	R += bTracksDiffer ? TEXT("  tracks DIFFER\n") : TEXT("  tracks same\n");

	struct FChange { int32 Idx; int32 O; };
	TArray<FChange> Changes;
	int32 Same = 0, Unmatched = 0;
	for (int32 i = 0; i < Anim->Notifies.Num(); ++i)
	{
		const FAnimNotifyEvent& E = Anim->Notifies[i];
		const UObject* NOb = NotifyObject(E);
		const FString Fam = NOb ? Family(NOb->GetClass()->GetName()) : FString();
		const FString Asset = AssetOf(NOb);
		const FString Attach = AttachOf(NOb);
		// pass 0: same attach point too (pairs like left / right wing sounds at the same time), pass 1: any attach point
		int32 Best = INDEX_NONE;
		for (int32 Pass = 0; Pass < 2 && Best == INDEX_NONE; ++Pass)
		{
			double BestDt = 0.02;
			for (int32 j = 0; j < Orig.Num(); ++j)
			{
				const FOrig& O = Orig[j];
				if (O.bUsed || O.Family != Fam || O.Asset != Asset || (Pass == 0 && O.Attach != Attach))
				{
					continue;
				}
				// identical candidates (same time, asset, attach): prefer the one on our current track, so a run on an
				// already-correct animation reports no change
				const double Dt = FMath::Abs(O.Time - E.GetTime()) + (O.Track == E.TrackIndex ? 0.0 : 1e-6);
				if (Dt <= BestDt)
				{
					BestDt = Dt;
					Best = j;
				}
			}
		}
		if (Best == INDEX_NONE)
		{
			Unmatched++;
			R += FString::Printf(TEXT("  UNMATCHED %d t=%.6f %s %s\n"), i, E.GetTime(), *Fam, *Asset);
			continue;
		}
		Orig[Best].bUsed = true;
		const FOrig& O = Orig[Best];
		const FName OurTrack = Anim->AnimNotifyTracks.IsValidIndex(E.TrackIndex) ? Anim->AnimNotifyTracks[E.TrackIndex].TrackName : NAME_None;
		const bool bDiff = E.TrackIndex != O.Track || (Tracks.IsValidIndex(O.Track) && OurTrack != Tracks[O.Track]) ||
			FMath::Abs(E.GetTime() - O.Time) > 1e-5 || FMath::Abs(E.GetDuration() - O.Duration) > 1e-5;
		if (bDiff)
		{
			R += FString::Printf(TEXT("  %d %s %s: track %d(%s) -> %d(%s), t %.6f -> %.6f, dur %.6f -> %.6f\n"), i, *Fam, *Asset,
				E.TrackIndex, *OurTrack.ToString(), O.Track, Tracks.IsValidIndex(O.Track) ? *Tracks[O.Track].ToString() : TEXT("?"),
				E.GetTime(), O.Time, E.GetDuration(), O.Duration);
			Changes.Add({ i, Best });
		}
		else
		{
			Same++;
		}
	}
	for (const FOrig& O : Orig)
	{
		if (!O.bUsed && (O.Family == TEXT("PlaySound") || O.Family.Contains(TEXT("Niagara")) || O.Family == TEXT("FootStep")))
		{
			R += FString::Printf(TEXT("  not in ours: t=%.6f track %d %s %s\n"), O.Time, O.Track, *O.Family, *O.Asset);
		}
	}
	R += FString::Printf(TEXT("  matched same %d, to change %d, unmatched %d\n"), Same, Changes.Num(), Unmatched);

	if (bApply && (bTracksDiffer || Changes.Num() > 0) && Tracks.Num() > 0)
	{
		Anim->Modify();
		if (bTracksDiffer)
		{
			Anim->AnimNotifyTracks.Reset();
			for (const FName& N : Tracks)
			{
				Anim->AnimNotifyTracks.Add(FAnimNotifyTrack(N, FLinearColor::White));
			}
		}
		for (const FChange& C : Changes)
		{
			FAnimNotifyEvent& E = Anim->Notifies[C.Idx];
			const FOrig& O = Orig[C.O];
			E.TrackIndex = O.Track;
			E.Link(Anim, (float)O.Time, O.Slot);
			E.TriggerTimeOffset = (float)O.TrigOff;
			if (O.Duration > 0)
			{
				E.SetDuration((float)O.Duration);
				E.EndLink.Link(Anim, (float)(O.Time + O.Duration), O.Slot);
				E.EndTriggerTimeOffset = (float)O.EndTrigOff;
			}
		}
		for (FAnimNotifyEvent& E : Anim->Notifies)
		{
			if (!Anim->AnimNotifyTracks.IsValidIndex(E.TrackIndex))
			{
				E.TrackIndex = 0;
			}
		}
		Anim->RefreshCacheData();
		Anim->PostEditChange();
		Anim->MarkPackageDirty();
		R += TEXT("  applied\n");
	}
	return R;
}
