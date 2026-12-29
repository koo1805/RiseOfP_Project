#include "ROPMontageImportLibrary.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify_PlaySound.h"
#include "Animation/AnimSequenceBase.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "FileHelpers.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "ROPEditorSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundBase.h"
#include "UObject/Package.h"

namespace ROPMontage
{
	static const TCHAR* GamePrefix = TEXT("LiesofP/Content/");

	/** "LiesofP/Content/A/B.3" -> "/Game/A/B.B" (empty if not a game path) */
	static FString RefObjectPath(const TSharedPtr<FJsonObject>& Ref)
	{
		FString P;
		if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectPath"), P))
		{
			return FString();
		}
		int32 Dot;
		if (P.FindLastChar(TEXT('.'), Dot))
		{
			P.LeftInline(Dot);
		}
		if (!P.RemoveFromStart(GamePrefix))
		{
			return FString();
		}
		const FString Pkg = TEXT("/Game/") + P;
		return Pkg + TEXT(".") + FPackageName::GetShortName(Pkg);
	}

	/** "LAnimNotify_PlaySound'MT_X:LAnimNotify_PlaySound_17'" -> class "LAnimNotify_PlaySound", object "LAnimNotify_PlaySound_17" */
	static void SplitRefName(const TSharedPtr<FJsonObject>& Ref, FString& OutClass, FString& OutObject)
	{
		FString N;
		OutClass.Reset();
		OutObject.Reset();
		if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectName"), N))
		{
			return;
		}
		int32 Q;
		if (N.FindChar(TEXT('\''), Q))
		{
			OutClass = N.Left(Q);
			FString Inner = N.Mid(Q + 1);
			Inner.RemoveFromEnd(TEXT("'"));
			int32 C;
			OutObject = Inner.FindLastChar(TEXT(':'), C) ? Inner.Mid(C + 1) : Inner;
		}
	}

	static double Num(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Default)
	{
		double V;
		return (O.IsValid() && O->TryGetNumberField(Key, V)) ? V : Default;
	}

	static const TSharedPtr<FJsonObject>* Obj(const TSharedPtr<FJsonObject>& O, const TCHAR* Key)
	{
		const TSharedPtr<FJsonObject>* R = nullptr;
		return (O.IsValid() && O->TryGetObjectField(Key, R)) ? R : nullptr;
	}

	static FString BuildOne(const FString& GamePath, bool bReplace, const TArray<FString>& Exclude, TMap<FString, int32>& Skipped, bool& bBuilt)
	{
		bBuilt = false;
		const UROPEditorSettings* S = GetDefault<UROPEditorSettings>();
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(S->FModelContentRoot.Path, GamePath.Mid(6) + TEXT(".json"))))
		{
			return TEXT("no json");
		}
		TArray<TSharedPtr<FJsonValue>> Exports;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Exports))
		{
			return TEXT("bad json");
		}
		TSharedPtr<FJsonObject> Main;
		TMap<FString, TSharedPtr<FJsonObject>> ByName;
		for (const TSharedPtr<FJsonValue>& V : Exports)
		{
			const TSharedPtr<FJsonObject> E = V->AsObject();
			if (!E.IsValid())
			{
				continue;
			}
			FString Type, Name;
			E->TryGetStringField(TEXT("Type"), Type);
			E->TryGetStringField(TEXT("Name"), Name);
			ByName.Add(Name, E);
			if (Type == TEXT("AnimMontage") && !Main.IsValid())
			{
				Main = E;
			}
		}
		const TSharedPtr<FJsonObject>* PropsPtr = Obj(Main, TEXT("Properties"));
		if (!PropsPtr)
		{
			return TEXT("no AnimMontage export");
		}
		const TSharedPtr<FJsonObject>& P = *PropsPtr;

		// slots and segments (load every animation first)
		struct FSeg { UAnimSequenceBase* Anim; double StartPos, AnimStart, AnimEnd, Rate; int32 Loops; };
		struct FSlot { FName Name; TArray<FSeg> Segs; };
		TArray<FSlot> Slots;
		const TArray<TSharedPtr<FJsonValue>>* SlotArr = nullptr;
		if (!P->TryGetArrayField(TEXT("SlotAnimTracks"), SlotArr) || SlotArr->Num() == 0)
		{
			return TEXT("no slot tracks");
		}
		for (const TSharedPtr<FJsonValue>& SV : *SlotArr)
		{
			const TSharedPtr<FJsonObject> SO = SV->AsObject();
			FSlot& Slot = Slots.AddDefaulted_GetRef();
			Slot.Name = FName(SO->GetStringField(TEXT("SlotName")));
			const TSharedPtr<FJsonObject>* Track = Obj(SO, TEXT("AnimTrack"));
			const TArray<TSharedPtr<FJsonValue>>* SegArr = nullptr;
			if (!Track || !(*Track)->TryGetArrayField(TEXT("AnimSegments"), SegArr))
			{
				continue;
			}
			for (const TSharedPtr<FJsonValue>& GV : *SegArr)
			{
				const TSharedPtr<FJsonObject> GO = GV->AsObject();
				const TSharedPtr<FJsonObject>* Ref = Obj(GO, TEXT("AnimReference"));
				const FString AnimPath = Ref ? RefObjectPath(*Ref) : FString();
				UAnimSequenceBase* Anim = AnimPath.IsEmpty() ? nullptr : LoadObject<UAnimSequenceBase>(nullptr, *AnimPath);
				if (!Anim)
				{
					return FString::Printf(TEXT("missing animation %s"), *AnimPath);
				}
				Slot.Segs.Add({ Anim, Num(GO, TEXT("StartPos"), 0), Num(GO, TEXT("AnimStartTime"), 0), Num(GO, TEXT("AnimEndTime"), Anim->GetPlayLength()),
					Num(GO, TEXT("AnimPlayRate"), 1), (int32)Num(GO, TEXT("LoopingCount"), 1) });
			}
		}
		USkeleton* Skeleton = nullptr;
		for (const FSlot& Slot : Slots)
		{
			for (const FSeg& G : Slot.Segs)
			{
				Skeleton = Skeleton ? Skeleton : G.Anim->GetSkeleton();
			}
		}
		if (!Skeleton)
		{
			return TEXT("no skeleton");
		}

		// asset
		const FString Name = FPackageName::GetShortName(GamePath);
		UPackage* Pkg = CreatePackage(*GamePath);
		Pkg->FullyLoad();
		UAnimMontage* M = FindObject<UAnimMontage>(Pkg, *Name);
		if (M && !bReplace)
		{
			return TEXT("exists (skipped)");
		}
		const bool bNew = (M == nullptr);
		if (bNew)
		{
			M = NewObject<UAnimMontage>(Pkg, *Name, RF_Public | RF_Standalone | RF_Transactional);
		}
		M->Modify();
		M->SetSkeleton(Skeleton);
		M->SlotAnimTracks.Reset();
		M->CompositeSections.Reset();
		M->Notifies.Reset();
		M->AnimNotifyTracks.Reset();

		for (const FSlot& Slot : Slots)
		{
			FSlotAnimationTrack& T = M->SlotAnimTracks.AddDefaulted_GetRef();
			T.SlotName = Slot.Name;
			for (const FSeg& G : Slot.Segs)
			{
				FAnimSegment Seg;
				Seg.SetAnimReference(G.Anim, true);
				Seg.StartPos = (float)G.StartPos;
				Seg.AnimStartTime = (float)G.AnimStart;
				Seg.AnimEndTime = (float)G.AnimEnd;
				Seg.AnimPlayRate = (float)G.Rate;
				Seg.LoopingCount = G.Loops;
				T.AnimTrack.AnimSegments.Add(Seg);
			}
		}
		double Length = Num(P, TEXT("SequenceLength"), 0);
		if (Length <= 0)
		{
			for (const FSlotAnimationTrack& T : M->SlotAnimTracks)
			{
				Length = FMath::Max(Length, (double)T.AnimTrack.GetLength());
			}
		}
		M->SetCompositeLength((float)Length);

		if (const TSharedPtr<FJsonObject>* BI = Obj(P, TEXT("BlendIn")))
		{
			M->BlendIn.SetBlendTime((float)Num(*BI, TEXT("BlendTime"), M->BlendIn.GetBlendTime()));
		}
		if (const TSharedPtr<FJsonObject>* BO = Obj(P, TEXT("BlendOut")))
		{
			M->BlendOut.SetBlendTime((float)Num(*BO, TEXT("BlendTime"), M->BlendOut.GetBlendTime()));
		}
		M->BlendOutTriggerTime = (float)Num(P, TEXT("BlendOutTriggerTime"), M->BlendOutTriggerTime);
		bool bAuto;
		if (P->TryGetBoolField(TEXT("bEnableAutoBlendOut"), bAuto))
		{
			M->bEnableAutoBlendOut = bAuto;
		}

		// sections
		const TArray<TSharedPtr<FJsonValue>>* SecArr = nullptr;
		if (P->TryGetArrayField(TEXT("CompositeSections"), SecArr))
		{
			for (const TSharedPtr<FJsonValue>& CV : *SecArr)
			{
				const TSharedPtr<FJsonObject> CO = CV->AsObject();
				FCompositeSection Sec;
				Sec.SectionName = FName(CO->GetStringField(TEXT("SectionName")));
				FString Next;
				Sec.NextSectionName = (CO->TryGetStringField(TEXT("NextSectionName"), Next) && Next != TEXT("None")) ? FName(Next) : NAME_None;
				Sec.Link(M, (float)Num(CO, TEXT("LinkValue"), 0), (int32)Num(CO, TEXT("SlotIndex"), 0));
				M->CompositeSections.Add(Sec);
			}
		}
		if (M->CompositeSections.Num() == 0)
		{
			FCompositeSection Sec;
			Sec.SectionName = TEXT("Default");
			Sec.Link(M, 0.f);
			M->CompositeSections.Add(Sec);
		}

		// notify tracks
		const TArray<TSharedPtr<FJsonValue>>* TrkArr = nullptr;
		if (P->TryGetArrayField(TEXT("AnimNotifyTracks"), TrkArr))
		{
			for (const TSharedPtr<FJsonValue>& TV : *TrkArr)
			{
				FString TN;
				TV->AsObject()->TryGetStringField(TEXT("TrackName"), TN);
				M->AnimNotifyTracks.Add(FAnimNotifyTrack(FName(TN), FLinearColor::White));
			}
		}
		if (M->AnimNotifyTracks.Num() == 0)
		{
			M->AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
		}

		// sound notifies
		int32 NumSound = 0, NumNoSound = 0;
		const TArray<TSharedPtr<FJsonValue>>* NotArr = nullptr;
		if (P->TryGetArrayField(TEXT("Notifies"), NotArr))
		{
			for (const TSharedPtr<FJsonValue>& NV : *NotArr)
			{
				const TSharedPtr<FJsonObject> NO = NV->AsObject();
				const TSharedPtr<FJsonObject>* NRef = Obj(NO, TEXT("Notify"));
				const TSharedPtr<FJsonObject>* SRef = Obj(NO, TEXT("NotifyStateClass"));
				FString Cls, ObjName;
				SplitRefName(NRef ? *NRef : (SRef ? *SRef : nullptr), Cls, ObjName);
				if (Cls.IsEmpty())
				{
					Skipped.FindOrAdd(TEXT("(empty)"))++;
					continue;
				}
				if (Cls != TEXT("LAnimNotify_PlaySound") && Cls != TEXT("AnimNotify_PlaySound"))
				{
					Skipped.FindOrAdd(Cls)++;
					continue;
				}
				const int32 SrcTrack = (int32)Num(NO, TEXT("TrackIndex"), 0);
				if (M->AnimNotifyTracks.IsValidIndex(SrcTrack) && Exclude.Contains(M->AnimNotifyTracks[SrcTrack].TrackName.ToString()))
				{
					Skipped.FindOrAdd(TEXT("PlaySound on excluded track ") + M->AnimNotifyTracks[SrcTrack].TrackName.ToString())++;
					continue;
				}
				const TSharedPtr<FJsonObject>* NP = nullptr;
				if (const TSharedPtr<FJsonObject>* Exp = ByName.Find(ObjName))
				{
					NP = Obj(*Exp, TEXT("Properties"));
				}
				const TSharedPtr<FJsonObject>* SoundRef = NP ? Obj(*NP, TEXT("Sound")) : nullptr;
				const FString SoundPath = SoundRef ? RefObjectPath(*SoundRef) : FString();
				USoundBase* Sound = SoundPath.IsEmpty() ? nullptr : LoadObject<USoundBase>(nullptr, *SoundPath);
				if (!Sound)
				{
					NumNoSound++;
					Skipped.FindOrAdd(SoundPath.IsEmpty() ? TEXT("PlaySound without sound") : TEXT("PlaySound sound missing: ") + SoundPath)++;
					continue;
				}
				UAnimNotify_PlaySound* N = NewObject<UAnimNotify_PlaySound>(M, NAME_None, RF_Transactional);
				N->Sound = Sound;
				N->VolumeMultiplier = (float)Num(NP ? *NP : nullptr, TEXT("VolumeMultiplier"), 1.0);
				N->PitchMultiplier = (float)Num(NP ? *NP : nullptr, TEXT("PitchMultiplier"), 1.0);
				bool bFollow = false;
				FString Attach;
				if (NP && (*NP)->TryGetBoolField(TEXT("bFollow"), bFollow))
				{
					N->bFollow = bFollow;
				}
				if (NP && (*NP)->TryGetStringField(TEXT("AttachName"), Attach) && Attach != TEXT("None"))
				{
					N->AttachName = FName(Attach);
				}

				FAnimNotifyEvent& E = M->Notifies.AddDefaulted_GetRef();
				E.Notify = N;
				E.NotifyName = TEXT("PlaySound");
				E.Guid = FGuid::NewGuid();
				const int32 Track = (int32)Num(NO, TEXT("TrackIndex"), 0);
				E.TrackIndex = M->AnimNotifyTracks.IsValidIndex(Track) ? Track : 0;
				E.Link(M, (float)Num(NO, TEXT("LinkValue"), 0), (int32)Num(NO, TEXT("SlotIndex"), 0));
				E.TriggerTimeOffset = (float)Num(NO, TEXT("TriggerTimeOffset"), 0);
				E.EndTriggerTimeOffset = (float)Num(NO, TEXT("EndTriggerTimeOffset"), 0);
				E.NotifyTriggerChance = (float)Num(NO, TEXT("NotifyTriggerChance"), 1);
				bool bDS = true;
				if (NO->TryGetBoolField(TEXT("bTriggerOnDedicatedServer"), bDS))
				{
					E.bTriggerOnDedicatedServer = bDS;
				}
				NumSound++;
			}
		}

		M->UpdateLinkableElements();
		M->RefreshCacheData();
		M->PostEditChange();
		M->MarkPackageDirty();
		if (bNew)
		{
			FAssetRegistryModule::AssetCreated(M);
		}
		if (!UEditorLoadingAndSavingUtils::SavePackages({ Pkg }, false))
		{
			return TEXT("save failed");
		}
		bBuilt = true;
		int32 NumSegs = 0;
		for (const FSlotAnimationTrack& T : M->SlotAnimTracks)
		{
			NumSegs += T.AnimTrack.AnimSegments.Num();
		}
		return FString::Printf(TEXT("ok len %.3f slots %d segs %d sections %d tracks %d sound %d%s"), Length, M->SlotAnimTracks.Num(), NumSegs,
			M->CompositeSections.Num(), M->AnimNotifyTracks.Num(), NumSound, NumNoSound ? *FString::Printf(TEXT(" (no sound %d)"), NumNoSound) : TEXT(""));
	}
}

int32 UROPMontageImportLibrary::ImportFModelMontages(const TArray<FString>& GamePaths, bool bReplaceExisting, const TArray<FString>& ExcludeNotifyTracks, FString& OutReport)
{
	int32 Built = 0;
	TMap<FString, int32> Skipped;
	FScopedSlowTask Task(GamePaths.Num(), FText::FromString(TEXT("Importing montages")));
	Task.MakeDialog(true);
	for (const FString& GamePath : GamePaths)
	{
		if (Task.ShouldCancel())
		{
			break;
		}
		Task.EnterProgressFrame(1, FText::FromString(FPackageName::GetShortName(GamePath)));
		bool bBuilt = false;
		const FString Line = ROPMontage::BuildOne(GamePath, bReplaceExisting, ExcludeNotifyTracks, Skipped, bBuilt);
		Built += bBuilt ? 1 : 0;
		OutReport += GamePath + TEXT(": ") + Line + TEXT("\n");
	}
	Skipped.ValueSort([](int32 A, int32 B) { return A > B; });
	OutReport += TEXT("--- notifies not imported (class: count)\n");
	for (const TPair<FString, int32>& KV : Skipped)
	{
		OutReport += FString::Printf(TEXT("%s: %d\n"), *KV.Key, KV.Value);
	}
	return Built;
}

TSharedPtr<FJsonObject> UROPMontageImportLibrary::LoadFModelMontageProperties(const FString& GamePath, FString& OutError)
{
	const UROPEditorSettings* S = GetDefault<UROPEditorSettings>();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(S->FModelContentRoot.Path, GamePath.Mid(6) + TEXT(".json"))))
	{
		OutError = TEXT("no json");
		return nullptr;
	}
	TArray<TSharedPtr<FJsonValue>> Exports;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Exports))
	{
		OutError = TEXT("bad json");
		return nullptr;
	}
	for (const TSharedPtr<FJsonValue>& V : Exports)
	{
		const TSharedPtr<FJsonObject> E = V->AsObject();
		FString Type;
		if (E.IsValid() && E->TryGetStringField(TEXT("Type"), Type) && Type == TEXT("AnimMontage"))
		{
			if (const TSharedPtr<FJsonObject>* P = ROPMontage::Obj(E, TEXT("Properties")))
			{
				return *P;
			}
		}
	}
	OutError = TEXT("no AnimMontage export");
	return nullptr;
}

FString UROPMontageImportLibrary::AppendHoldSection(UAnimMontage* M, FName SectionName, float AnimStart, float AnimEnd, int32 LoopCount)
{
	if (!M || M->SlotAnimTracks.Num() != 1 || M->SlotAnimTracks[0].AnimTrack.AnimSegments.IsEmpty())
	{
		return TEXT("skip: needs a montage with one slot and a segment");
	}
	if (M->IsValidSectionName(SectionName))
	{
		return FString::Printf(TEXT("same %s"), *M->GetName());
	}

	const float OldLength = M->GetPlayLength();
	TArray<FAnimSegment>& Segments = M->SlotAnimTracks[0].AnimTrack.AnimSegments;
	FAnimSegment Segment = Segments.Last();
	if (!Segment.GetAnimReference() || AnimEnd > Segment.GetAnimReference()->GetPlayLength() + 1e-3f || AnimEnd <= AnimStart || LoopCount < 1)
	{
		return FString::Printf(TEXT("skip %s: bad range"), *M->GetName());
	}

	M->Modify();
	Segment.StartPos = OldLength;
	Segment.AnimStartTime = AnimStart;
	Segment.AnimEndTime = AnimEnd;
	Segment.LoopingCount = LoopCount;
	Segments.Add(Segment);
	const float NewLength = OldLength + Segment.GetLength();
	M->SetCompositeLength(NewLength);

	const int32 SectionIndex = M->AddAnimCompositeSection(SectionName, OldLength);
	if (M->CompositeSections.IsValidIndex(SectionIndex))
	{
		M->CompositeSections[SectionIndex].NextSectionName = NAME_None;
	}
	M->PostEditChange();
	M->MarkPackageDirty();
	return FString::Printf(TEXT("added %s to %s: %.3f -> %.3f"), *SectionName.ToString(), *M->GetName(), OldLength, M->GetPlayLength());
}

FString UROPMontageImportLibrary::SyncMontageSegmentsFromFModel(UAnimMontage* M, bool bApply)
{
	using namespace ROPMontage;
	if (!M)
	{
		return TEXT("skip: no montage");
	}
	const FString GamePath = M->GetPackage()->GetName();
	FString Error;
	const TSharedPtr<FJsonObject> P = LoadFModelMontageProperties(GamePath, Error);
	if (!P.IsValid())
	{
		return FString::Printf(TEXT("skip %s: %s"), *GamePath, *Error);
	}

	// original segments, matched by slot / segment index
	const TArray<TSharedPtr<FJsonValue>>* SlotArr = nullptr;
	if (!P->TryGetArrayField(TEXT("SlotAnimTracks"), SlotArr) || SlotArr->Num() != M->SlotAnimTracks.Num())
	{
		return FString::Printf(TEXT("skip %s: slot count differs"), *GamePath);
	}
	struct FOrigSeg { double StartPos, AnimStart, AnimEnd, Rate; int32 Loops; };
	TArray<TArray<FOrigSeg>> Orig;
	for (int32 i = 0; i < SlotArr->Num(); ++i)
	{
		const TSharedPtr<FJsonObject> SO = (*SlotArr)[i]->AsObject();
		const TSharedPtr<FJsonObject>* Track = Obj(SO, TEXT("AnimTrack"));
		const TArray<TSharedPtr<FJsonValue>>* SegArr = nullptr;
		TArray<FOrigSeg>& Segs = Orig.AddDefaulted_GetRef();
		if (Track && (*Track)->TryGetArrayField(TEXT("AnimSegments"), SegArr))
		{
			for (const TSharedPtr<FJsonValue>& GV : *SegArr)
			{
				const TSharedPtr<FJsonObject> GO = GV->AsObject();
				Segs.Add({ Num(GO, TEXT("StartPos"), 0), Num(GO, TEXT("AnimStartTime"), 0), Num(GO, TEXT("AnimEndTime"), -1),
					Num(GO, TEXT("AnimPlayRate"), 1), (int32)Num(GO, TEXT("LoopingCount"), 1) });
			}
		}
		if (Segs.Num() != M->SlotAnimTracks[i].AnimTrack.AnimSegments.Num())
		{
			return FString::Printf(TEXT("skip %s: segment count differs in slot %d"), *GamePath, i);
		}
	}

	const float OldLength = M->GetPlayLength();
	float NewLength = (float)Num(P, TEXT("SequenceLength"), 0);
	int32 SegChanges = 0;
	for (int32 i = 0; i < Orig.Num(); ++i)
	{
		for (int32 j = 0; j < Orig[i].Num(); ++j)
		{
			const FAnimSegment& Seg = M->SlotAnimTracks[i].AnimTrack.AnimSegments[j];
			const FOrigSeg& O = Orig[i][j];
			const UAnimSequenceBase* Anim = Seg.GetAnimReference();
			const double End = O.AnimEnd < 0 ? (Anim ? Anim->GetPlayLength() : Seg.AnimEndTime) : O.AnimEnd;
			if (!FMath::IsNearlyEqual(Seg.StartPos, (float)O.StartPos, 1e-3f) || !FMath::IsNearlyEqual(Seg.AnimStartTime, (float)O.AnimStart, 1e-3f)
				|| !FMath::IsNearlyEqual(Seg.AnimEndTime, (float)End, 1e-3f) || !FMath::IsNearlyEqual(Seg.AnimPlayRate, (float)O.Rate, 1e-3f)
				|| Seg.LoopingCount != O.Loops)
			{
				++SegChanges;
			}
			if (Anim && End > Anim->GetPlayLength() + 1e-3f)
			{
				return FString::Printf(TEXT("skip %s: %s is %.4f s, original segment needs %.4f s (re-import the animation first)"),
					*GamePath, *Anim->GetName(), Anim->GetPlayLength(), End);
			}
		}
	}
	if (NewLength <= 0.f)
	{
		NewLength = OldLength;
	}
	if (SegChanges == 0 && FMath::IsNearlyEqual(OldLength, NewLength, 1e-3f))
	{
		return FString::Printf(TEXT("same %s"), *GamePath);
	}

	// notifies that ended at the old end and have a longer original
	struct FNotifyTime { float Start, Duration; };
	TArray<FNotifyTime> Times;
	for (const FAnimNotifyEvent& N : M->Notifies)
	{
		Times.Add({ N.GetTime(), N.GetDuration() });
	}
	TArray<TPair<float, float>> OrigNotifies;
	const TArray<TSharedPtr<FJsonValue>>* NotArr = nullptr;
	if (P->TryGetArrayField(TEXT("Notifies"), NotArr))
	{
		for (const TSharedPtr<FJsonValue>& NV : *NotArr)
		{
			const TSharedPtr<FJsonObject> NO = NV->AsObject();
			OrigNotifies.Add({ (float)Num(NO, TEXT("LinkValue"), 0), (float)Num(NO, TEXT("Duration"), 0) });
		}
	}
	int32 Lengthened = 0;
	for (FNotifyTime& T : Times)
	{
		if (T.Duration <= 0.f || !FMath::IsNearlyEqual(T.Start + T.Duration, OldLength, 2e-3f) || NewLength <= OldLength)
		{
			continue;
		}
		for (const TPair<float, float>& O : OrigNotifies)
		{
			if (FMath::Abs(O.Key - T.Start) < 5e-3f && O.Value > T.Duration + 1e-4f)
			{
				T.Duration = FMath::Min(O.Value, NewLength - T.Start);
				++Lengthened;
				break;
			}
		}
	}
	const FString Line = FString::Printf(TEXT("%s %s: length %.4f -> %.4f, segments changed %d, notifies lengthened %d"),
		bApply ? TEXT("fixed") : TEXT("would fix"), *GamePath, OldLength, NewLength, SegChanges, Lengthened);
	if (!bApply)
	{
		return Line;
	}

	M->Modify();
	for (int32 i = 0; i < Orig.Num(); ++i)
	{
		for (int32 j = 0; j < Orig[i].Num(); ++j)
		{
			FAnimSegment& Seg = M->SlotAnimTracks[i].AnimTrack.AnimSegments[j];
			const FOrigSeg& O = Orig[i][j];
			const UAnimSequenceBase* Anim = Seg.GetAnimReference();
			Seg.StartPos = (float)O.StartPos;
			Seg.AnimStartTime = (float)O.AnimStart;
			Seg.AnimEndTime = (float)(O.AnimEnd < 0 ? (Anim ? Anim->GetPlayLength() : Seg.AnimEndTime) : O.AnimEnd);
			Seg.AnimPlayRate = (float)O.Rate;
			Seg.LoopingCount = O.Loops;
		}
	}
	M->SetCompositeLength(NewLength);

	// sections: original times when the count matches
	const TArray<TSharedPtr<FJsonValue>>* SecArr = nullptr;
	if (P->TryGetArrayField(TEXT("CompositeSections"), SecArr) && SecArr->Num() == M->CompositeSections.Num())
	{
		for (int32 i = 0; i < SecArr->Num(); ++i)
		{
			const TSharedPtr<FJsonObject> CO = (*SecArr)[i]->AsObject();
			M->CompositeSections[i].Link(M, (float)Num(CO, TEXT("LinkValue"), M->CompositeSections[i].GetTime()), (int32)Num(CO, TEXT("SlotIndex"), 0));
		}
	}

	// notifies back at their times (linked to the new segments)
	for (int32 i = 0; i < M->Notifies.Num() && i < Times.Num(); ++i)
	{
		FAnimNotifyEvent& N = M->Notifies[i];
		const float Start = FMath::Clamp(Times[i].Start, 0.f, NewLength);
		N.Link(M, Start, N.GetSlotIndex());
		N.TriggerTimeOffset = GetTriggerTimeOffsetForType(M->CalculateOffsetForNotify(Start));
		if (N.NotifyStateClass)
		{
			const float Duration = FMath::Clamp(Times[i].Duration, 0.f, NewLength - Start);
			N.SetDuration(Duration);
			N.EndLink.Link(M, Start + Duration, N.GetSlotIndex());
			N.EndTriggerTimeOffset = GetTriggerTimeOffsetForType(M->CalculateOffsetForNotify(Start + Duration));
		}
	}
	M->UpdateLinkableElements();
	M->RefreshCacheData();
	M->MarkPackageDirty();
	return Line;
}
