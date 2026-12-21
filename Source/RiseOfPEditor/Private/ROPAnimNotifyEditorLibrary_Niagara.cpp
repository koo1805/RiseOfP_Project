// UROPAnimNotifyEditorLibrary::ImportNiagaraNotifiesFromFModel (2026-12-01): original L*NiagaraEffect notifies -> ROP notifies.
#include "ROPAnimNotifyEditorLibrary.h"

#include "Animation/AnimNotifyState/ROPAnimNotifyState_CommonTrail.h"
#include "Animation/AnimNotifyState/ROPAnimNotifyState_PlayLoopSound.h"
#include "Animation/AnimNotifyState/ROPAnimNotifyState_TimedGroundSkillFx.h"
#include "Sound/SoundBase.h"
#include "Animation/AnimNotifyState/ROPAnimNotifyState_TimedNiagaraEffect.h"
#include "Animation/AnimNotify/ROPAnimNotify_PlayNiagaraEffect.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/AnimSequenceBase.h"
#include "AnimNotifyState_TimedNiagaraEffect.h"
#include "AnimNotify_PlayNiagaraEffect.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NiagaraSystem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace ROPNiagaraImport
{
	double Num(const TSharedPtr<FJsonObject>& O, const TCHAR* F, double Def = 0)
	{
		double V = Def;
		return (O.IsValid() && O->TryGetNumberField(F, V)) ? V : Def;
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

	// "Type'Outer:Name'" -> Name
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
		const int32 Cut = FMath::Max(N.Find(TEXT("."), ESearchCase::IgnoreCase, ESearchDir::FromEnd), N.Find(TEXT(":"), ESearchCase::IgnoreCase, ESearchDir::FromEnd));
		return Cut >= 0 ? N.Mid(Cut + 1) : N;
	}

	// "LiesofP/Content/A/B/Name.123" -> "/Game/A/B/Name.Name"
	FString GamePathOf(const TSharedPtr<FJsonObject>& Ref)
	{
		FString P;
		if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectPath"), P))
		{
			return FString();
		}
		P.RemoveFromStart(TEXT("LiesofP/Content/"));
		int32 Dot = INDEX_NONE;
		if (P.FindLastChar(TEXT('.'), Dot))
		{
			P = P.Left(Dot);
		}
		return TEXT("/Game/") + P + TEXT(".") + FPaths::GetBaseFilename(P);
	}

	FVector Vec(const TSharedPtr<FJsonObject>& O, const TCHAR* F)
	{
		const TSharedPtr<FJsonObject>* V = nullptr;
		if (O.IsValid() && O->TryGetObjectField(F, V))
		{
			return FVector(Num(*V, TEXT("X")), Num(*V, TEXT("Y")), Num(*V, TEXT("Z")));
		}
		return FVector::ZeroVector;
	}

	FRotator Rot(const TSharedPtr<FJsonObject>& O, const TCHAR* F)
	{
		const TSharedPtr<FJsonObject>* V = nullptr;
		if (O.IsValid() && O->TryGetObjectField(F, V))
		{
			return FRotator(Num(*V, TEXT("Pitch")), Num(*V, TEXT("Yaw")), Num(*V, TEXT("Roll")));
		}
		return FRotator::ZeroRotator;
	}

	bool Bool(const TSharedPtr<FJsonObject>& O, const TCHAR* F, bool Def)
	{
		bool B = Def;
		return (O.IsValid() && O->TryGetBoolField(F, B)) ? B : Def;
	}

	bool IsEnabledInOrig(const TSharedPtr<FJsonObject>& O)
	{
		return Bool(O, TEXT("Enabled"), true) && Bool(O, TEXT("bEnabled"), true);
	}

	// 원작 트랙 이름 목록이 우리 트랙 안에 같은 순서로 이어져 있는 시작 위치(OutOffset)를 찾는다 (앞뒤 추가 트랙 MotionWarping/Combo 등 허용)
	bool FindOriginalTrackOffset(const UAnimSequenceBase* Anim, const TSharedPtr<FJsonObject>& Props, int32& OutOffset, FString& InOutReport)
	{
		TArray<FName> OrigTracks;
		const TArray<TSharedPtr<FJsonValue>>* TA = nullptr;
		if (Props.IsValid() && Props->TryGetArrayField(TEXT("AnimNotifyTracks"), TA))
		{
			for (const TSharedPtr<FJsonValue>& T : *TA)
			{
				FString N;
				if (T->AsObject().IsValid())
				{
					T->AsObject()->TryGetStringField(TEXT("TrackName"), N);
				}
				OrigTracks.Add(FName(*N));
			}
		}
		OutOffset = INDEX_NONE;
		for (int32 Offset = 0; Offset + OrigTracks.Num() <= Anim->AnimNotifyTracks.Num(); ++Offset)
		{
			bool bSame = true;
			for (int32 i = 0; bSame && i < OrigTracks.Num(); ++i)
			{
				bSame = Anim->AnimNotifyTracks[Offset + i].TrackName == OrigTracks[i];
			}
			if (bSame)
			{
				OutOffset = Offset;
				break;
			}
		}
		if (OutOffset == INDEX_NONE)
		{
			InOutReport += FString::Printf(TEXT("  SKIP: original %d tracks not found in order in our %d tracks - run SyncNotifiesWithFModel first\n"),
				OrigTracks.Num(), Anim->AnimNotifyTracks.Num());
			return false;
		}
		if (OutOffset > 0 || OrigTracks.Num() != Anim->AnimNotifyTracks.Num())
		{
			InOutReport += FString::Printf(TEXT("  tracks: original %d at our %d..%d (ours %d)\n"),
				OrigTracks.Num(), OutOffset, OutOffset + OrigTracks.Num() - 1, Anim->AnimNotifyTracks.Num());
		}
		return true;
	}

	void FloatMap(const TSharedPtr<FJsonObject>& O, TMap<FName, float>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (O.IsValid() && O->TryGetArrayField(TEXT("ApplyVariableFloat"), A))
		{
			for (const TSharedPtr<FJsonValue>& V : *A)
			{
				FString K;
				V->AsObject()->TryGetStringField(TEXT("Key"), K);
				Out.Add(FName(K), (float)Num(V->AsObject(), TEXT("Value")));
			}
		}
	}

	void VecMap(const TSharedPtr<FJsonObject>& O, TMap<FName, FVector>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (O.IsValid() && O->TryGetArrayField(TEXT("ApplyVariableVector3"), A))
		{
			for (const TSharedPtr<FJsonValue>& V : *A)
			{
				FString K;
				V->AsObject()->TryGetStringField(TEXT("Key"), K);
				Out.Add(FName(K), Vec(V->AsObject(), TEXT("Value")));
			}
		}
	}

	void NameList(const TSharedPtr<FJsonObject>& O, const TCHAR* F, TArray<FName>& Out)
	{
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (O.IsValid() && O->TryGetArrayField(F, A))
		{
			for (const TSharedPtr<FJsonValue>& V : *A)
			{
				const FString S = V->AsString();
				const int32 C = S.Find(TEXT("::"));
				Out.Add(FName(C >= 0 ? S.Mid(C + 2) : S));  // ELWeaponAttachPointType::E_R -> E_R
			}
		}
	}

	struct FNew
	{
		UObject* Obj = nullptr;
		bool bState = false;
		int32 Track = 0;
		int32 Slot = 0;
		double T = 0, D = 0, TO = 0, ETO = 0;
	};
}

FString UROPAnimNotifyEditorLibrary::ImportNiagaraNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply)
{
	using namespace ROPNiagaraImport;
	if (!Anim)
	{
		return TEXT("no animation");
	}
	FString Text;
	TArray<TSharedPtr<FJsonValue>> Root;
	if (!FFileHelper::LoadFileToString(Text, *JsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
	{
		return TEXT("cannot read ") + JsonPath;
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
	FString R = FString::Printf(TEXT("%s%s\n"), *Anim->GetName(), bApply ? TEXT(" (apply)") : TEXT(" (dry)"));
	int32 TrackOffset = 0;
	if (!FindOriginalTrackOffset(Anim, *PP, TrackOffset, R))
	{
		return R;
	}

	TArray<FNew> News;
	int32 Missing = 0, Disabled = 0;
	const TArray<TSharedPtr<FJsonValue>>* NA = nullptr;
	if ((*PP)->TryGetArrayField(TEXT("Notifies"), NA))
	{
		for (const TSharedPtr<FJsonValue>& NV : *NA)
		{
			const TSharedPtr<FJsonObject> NO = NV->AsObject();
			const TSharedPtr<FJsonObject>* Ref = nullptr;
			if (!NO->TryGetObjectField(TEXT("Notify"), Ref) || TypeOfRef(*Ref).IsEmpty())
			{
				if (!NO->TryGetObjectField(TEXT("NotifyStateClass"), Ref))
				{
					continue;
				}
			}
			const FString Type = TypeOfRef(*Ref);
			const bool bState = Type == TEXT("LAnimNotifyState_TimedNiagaraEffect")
				|| Type == TEXT("AnimNotifyState_TimedNiagaraEffect")
				|| Type == TEXT("LAnimNotifyState_NiagaraTrailEffect");
			if (!bState && Type != TEXT("LAnimNotify_PlayNiagaraEffect") && Type != TEXT("AnimNotify_PlayNiagaraEffect"))
			{
				continue;
			}
			const TSharedPtr<FJsonObject>* Exp = ByName.Find(ShortRef(*Ref));
			const TSharedPtr<FJsonObject>* EP = nullptr;
			if (!Exp || !(*Exp)->TryGetObjectField(TEXT("Properties"), EP))
			{
				continue;
			}
			const TSharedPtr<FJsonObject> Pr = *EP;
			FNew N;
			N.bState = bState;
			N.Track = TrackOffset + (int32)Num(NO, TEXT("TrackIndex"));
			N.Slot = (int32)Num(NO, TEXT("SlotIndex"));
			N.T = Num(NO, TEXT("LinkValue"));
			N.D = Num(NO, TEXT("Duration"));
			N.TO = Num(NO, TEXT("TriggerTimeOffset"));
			N.ETO = Num(NO, TEXT("EndTriggerTimeOffset"));
			if (!IsEnabledInOrig(Pr))
			{
				Disabled++;
				continue;
			}
			const TSharedPtr<FJsonObject>* TRef = nullptr;
			const FString SysPath = Pr->TryGetObjectField(TEXT("Template"), TRef) ? GamePathOf(*TRef) : FString();
			if (SysPath.IsEmpty())
			{
				continue;
			}
			UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *SysPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Sys)
			{
				Missing++;
				R += FString::Printf(TEXT("  not built: %.3f %s\n"), N.T, *FPaths::GetBaseFilename(SysPath));
				continue;
			}
			FString Sock;
			Pr->TryGetStringField(TEXT("SocketName"), Sock);
			if (bApply)
			{
				if (bState)
				{
					UROPAnimNotifyState_TimedNiagaraEffect* S = NewObject<UROPAnimNotifyState_TimedNiagaraEffect>(Anim, NAME_None, RF_Transactional);
					S->Template = Sys;
					S->SocketName = FName(Sock);
					S->LocationOffset = Vec(Pr, TEXT("LocationOffset"));
					S->RotationOffset = Rot(Pr, TEXT("RotationOffset"));
					if (Pr->HasField(TEXT("Scale")))
					{
						S->Scale = Vec(Pr, TEXT("Scale"));
					}
					S->bDestroyAtEnd = Bool(Pr, TEXT("bDestroyAtEnd"), false);
					S->bAttached = Bool(Pr, TEXT("bAttached"), true);
					S->bUseAbsoluteRotation = Bool(Pr, TEXT("UseAbsoluteRotation"), false);
					S->bEnabled = Bool(Pr, TEXT("Enabled"), true);
					FloatMap(Pr, S->ApplyVariableFloat);
					VecMap(Pr, S->ApplyVariableVector3);
					NameList(Pr, TEXT("EnableWhenWeaponInListBroken"), S->EnableWhenWeaponInListBroken);
					NameList(Pr, TEXT("DisableWhenWeaponInListBroken"), S->DisableWhenWeaponInListBroken);
					N.Obj = S;
				}
				else
				{
					UROPAnimNotify_PlayNiagaraEffect* S = NewObject<UROPAnimNotify_PlayNiagaraEffect>(Anim, NAME_None, RF_Transactional);
					S->Template = Sys;
					S->SocketName = FName(Sock);
					S->LocationOffset = Vec(Pr, TEXT("LocationOffset"));
					S->RotationOffset = Rot(Pr, TEXT("RotationOffset"));
					S->Attached = Bool(Pr, TEXT("Attached"), true);
					S->bUseAbsoluteRotation = Bool(Pr, TEXT("UseAbsoluteRotation"), false);
					S->bEnabled = Bool(Pr, TEXT("Enabled"), true);
					FloatMap(Pr, S->ApplyVariableFloat);
					VecMap(Pr, S->ApplyVariableVector3);
					NameList(Pr, TEXT("EnableWhenWeaponInListBroken"), S->EnableWhenWeaponInListBroken);
					NameList(Pr, TEXT("DisableWhenWeaponInListBroken"), S->DisableWhenWeaponInListBroken);
					N.Obj = S;
				}
			}
			R += FString::Printf(TEXT("  + %.4f %s track %d %s @%s\n"), N.T,
				bState ? *FString::Printf(TEXT("dur %.4f"), N.D) : TEXT("once"), N.Track, *Sys->GetName(), *Sock);
			News.Add(N);
		}
	}

	int32 Removed = 0;
	const bool bHasOld = Anim->Notifies.ContainsByPredicate([](const FAnimNotifyEvent& E)
	{
		const UObject* O = E.Notify ? static_cast<const UObject*>(E.Notify) : static_cast<const UObject*>(E.NotifyStateClass);
		return O && (O->IsA<UAnimNotify_PlayNiagaraEffect>() || O->IsA<UAnimNotifyState_TimedNiagaraEffect>());
	});
	if (bApply && (News.Num() > 0 || bHasOld))
	{
		Anim->Modify();
		for (int32 i = Anim->Notifies.Num() - 1; i >= 0; --i)
		{
			const FAnimNotifyEvent& E = Anim->Notifies[i];
			const UObject* O = E.Notify ? static_cast<const UObject*>(E.Notify) : static_cast<const UObject*>(E.NotifyStateClass);
			if (O && (O->IsA<UAnimNotify_PlayNiagaraEffect>() || O->IsA<UAnimNotifyState_TimedNiagaraEffect>()))
			{
				Anim->Notifies.RemoveAt(i);
				Removed++;
			}
		}
		for (const FNew& N : News)
		{
			FAnimNotifyEvent& E = Anim->Notifies.AddDefaulted_GetRef();
			if (N.bState)
			{
				E.NotifyStateClass = Cast<UAnimNotifyState>(N.Obj);
			}
			else
			{
				E.Notify = Cast<UAnimNotify>(N.Obj);
			}
			E.NotifyName = FName(N.Obj->GetClass()->GetName());
			E.Guid = FGuid::NewGuid();
			E.TrackIndex = Anim->AnimNotifyTracks.IsValidIndex(N.Track) ? N.Track : 0;
			E.Link(Anim, (float)N.T, N.Slot);
			E.TriggerTimeOffset = (float)N.TO;
			if (N.bState)
			{
				E.SetDuration((float)N.D);
				E.EndLink.Link(Anim, (float)(N.T + N.D), N.Slot);
				E.EndTriggerTimeOffset = (float)N.ETO;
			}
		}
		Anim->RefreshCacheData();
		Anim->PostEditChange();
		Anim->MarkPackageDirty();
	}
	R += FString::Printf(TEXT("  niagara notifies: %d to add, %d removed, %d not built\n"), News.Num(), Removed, Missing);
	return R;
}

namespace ROPNiagaraImport
{
	// original ELPhysicalSurfaceType::E_X -> project surface type (same numbers as the original DefaultEngine: 1 water .. 31)
	EPhysicalSurface SurfaceOf(const FString& EnumText)
	{
		static const TCHAR* Names[] = { TEXT("WATER"), TEXT("OIL"), TEXT("BLOOD"), TEXT("LIQUID"), TEXT("FLUID"), TEXT("ASH"), TEXT("SNOW"),
			TEXT("GRASS"), TEXT("DIRT"), TEXT("SKIN"), TEXT("PLASTIC"), TEXT("CRYSTAL"), TEXT("METAL"), TEXT("STONE"), TEXT("WOOD"),
			TEXT("GLASS"), TEXT("CARCASSSKIN"), TEXT("CARPET"), TEXT("TREE"), TEXT("CARBON"), TEXT("WINE"), TEXT("EFFLUENT"), TEXT("SAND"),
			TEXT("DEEPSNOW"), TEXT("ICE"), TEXT("WOODDECK"), TEXT("DANCEFLOOR"), TEXT("BLOODPOOL"), TEXT("ROPENET"), TEXT("BLOODWAX"),
			TEXT("CARCASSDEADBODY") };
		FString S = EnumText;
		const int32 C = S.Find(TEXT("::"));
		if (C >= 0)
		{
			S = S.Mid(C + 2);
		}
		S.RemoveFromStart(TEXT("E_"));
		S = S.Replace(TEXT("_"), TEXT("")).ToUpper();
		for (int32 i = 0; i < UE_ARRAY_COUNT(Names); ++i)
		{
			if (S == Names[i])
			{
				return (EPhysicalSurface)(i + 1);
			}
		}
		return SurfaceType_Default;
	}
}

FString UROPAnimNotifyEditorLibrary::ImportGroundFxNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply)
{
	using namespace ROPNiagaraImport;
	if (!Anim)
	{
		return TEXT("no animation");
	}
	FString Text;
	TArray<TSharedPtr<FJsonValue>> Root;
	if (!FFileHelper::LoadFileToString(Text, *JsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
	{
		return TEXT("cannot read ") + JsonPath;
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
	FString R = FString::Printf(TEXT("%s%s\n"), *Anim->GetName(), bApply ? TEXT(" (apply)") : TEXT(" (dry)"));
	int32 TrackOffset = 0;
	if (!FindOriginalTrackOffset(Anim, *PP, TrackOffset, R))
	{
		return R;
	}

	TArray<FNew> News;
	int32 Skipped = 0;
	const double AnimLen = Anim->GetPlayLength();
	const TArray<TSharedPtr<FJsonValue>>* NA = nullptr;
	if ((*PP)->TryGetArrayField(TEXT("Notifies"), NA))
	{
		for (const TSharedPtr<FJsonValue>& NV : *NA)
		{
			const TSharedPtr<FJsonObject> NO = NV->AsObject();
			const TSharedPtr<FJsonObject>* Ref = nullptr;
			if (!NO->TryGetObjectField(TEXT("NotifyStateClass"), Ref) || TypeOfRef(*Ref).IsEmpty())
			{
				if (!NO->TryGetObjectField(TEXT("Notify"), Ref))
				{
					continue;
				}
			}
			const FString Type = TypeOfRef(*Ref);
			const bool bTimedGround = Type == TEXT("LAnimNotify_PlayTimedGroundSkillFx") || Type == TEXT("LAnimNotifyState_PlayTimedGroundSkillFx");
			const bool bInstantGround = Type == TEXT("LAnimNotify_PlayGroundSkillFx");
			if (!bTimedGround && !bInstantGround)
			{
				continue;
			}
			const TSharedPtr<FJsonObject>* Exp = ByName.Find(ShortRef(*Ref));
			const TSharedPtr<FJsonObject>* EP = nullptr;
			if (!Exp || !(*Exp)->TryGetObjectField(TEXT("Properties"), EP))
			{
				continue;
			}
			const TSharedPtr<FJsonObject> Pr = *EP;
			if (!IsEnabledInOrig(Pr))
			{
				continue;
			}
			FNew N;
			N.bState = true;
			N.Track = TrackOffset + (int32)Num(NO, TEXT("TrackIndex"));
			N.Slot = (int32)Num(NO, TEXT("SlotIndex"));
			N.T = Num(NO, TEXT("LinkValue"));
			N.D = Num(NO, TEXT("Duration"));
			if (bInstantGround && N.D <= 0.0)
			{
				const double MaxDur = FMath::Max(0.01, AnimLen - N.T);
				N.D = FMath::Min(1.0 / 30.0, MaxDur);
			}
			N.TO = Num(NO, TEXT("TriggerTimeOffset"));
			N.ETO = Num(NO, TEXT("EndTriggerTimeOffset"));

			TArray<FROPGroundSkillFx> List;
			FString Desc;
			int32 Have = 0, TotalItems = 0;
			const TArray<TSharedPtr<FJsonValue>>* FA = nullptr;
			if (Pr->TryGetArrayField(TEXT("FXList"), FA))
			{
				for (const TSharedPtr<FJsonValue>& FV : *FA)
				{
					const TSharedPtr<FJsonObject> FO = FV->AsObject();
					const TSharedPtr<FJsonObject>* SRef = nullptr;
					const FString SysPath = FO->TryGetObjectField(TEXT("Niagara"), SRef) ? GamePathOf(*SRef) : FString();
					if (SysPath.IsEmpty())
					{
						continue;
					}
					TotalItems++;
					FROPGroundSkillFx Fx;
					FString SurfaceText;
					FO->TryGetStringField(TEXT("PhysicalSurface"), SurfaceText);
					Fx.PhysicalSurface = SurfaceOf(SurfaceText);
					Fx.Niagara = LoadObject<UNiagaraSystem>(nullptr, *SysPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
					Have += Fx.Niagara ? 1 : 0;
					const TArray<TSharedPtr<FJsonValue>>* PA = nullptr;
					if (FO->TryGetArrayField(TEXT("ScalarParameters"), PA))
					{
						for (const TSharedPtr<FJsonValue>& PV : *PA)
						{
							FString K;
							PV->AsObject()->TryGetStringField(TEXT("Key"), K);
							Fx.ScalarParameters.Add(FName(K), (float)Num(PV->AsObject(), TEXT("Value")));
						}
					}
					if (FO->TryGetArrayField(TEXT("Vector2Parameters"), PA))
					{
						for (const TSharedPtr<FJsonValue>& PV : *PA)
						{
							FString K;
							PV->AsObject()->TryGetStringField(TEXT("Key"), K);
							const FVector V3 = Vec(PV->AsObject(), TEXT("Value"));
							Fx.Vector2Parameters.Add(FName(K), FVector2D(V3.X, V3.Y));
						}
					}
					if (FO->TryGetArrayField(TEXT("Vector3Parameters"), PA))
					{
						for (const TSharedPtr<FJsonValue>& PV : *PA)
						{
							FString K;
							PV->AsObject()->TryGetStringField(TEXT("Key"), K);
							Fx.Vector3Parameters.Add(FName(K), Vec(PV->AsObject(), TEXT("Value")));
						}
					}
					Desc += FString::Printf(TEXT(" [%d %s%s]"), (int32)Fx.PhysicalSurface.GetValue(), *FPaths::GetBaseFilename(SysPath), Fx.Niagara ? TEXT("") : TEXT(" (not built)"));
					List.Add(MoveTemp(Fx));
				}
			}
			FString Sock;
			Pr->TryGetStringField(TEXT("SocketName"), Sock);
			if (TotalItems == 0)
			{
				continue;
			}
			if (Have == 0)
			{
				Skipped++;
				R += FString::Printf(TEXT("  skip: %.3f @%s%s\n"), N.T, *Sock, *Desc);
				continue;
			}
			if (bApply)
			{
				UROPAnimNotifyState_TimedGroundSkillFx* S = NewObject<UROPAnimNotifyState_TimedGroundSkillFx>(Anim, NAME_None, RF_Transactional);
				S->FXList = MoveTemp(List);
				S->SocketName = FName(Sock);
				const TSharedPtr<FJsonObject>* OO = nullptr;
				if (Pr->TryGetObjectField(TEXT("Offset"), OO))
				{
					S->Offset.SetTranslation(Vec(*OO, TEXT("Translation")));
					const TSharedPtr<FJsonObject>* QO = nullptr;
					if ((*OO)->TryGetObjectField(TEXT("Rotation"), QO))
					{
						S->Offset.SetRotation(FQuat(Num(*QO, TEXT("X")), Num(*QO, TEXT("Y")), Num(*QO, TEXT("Z")), Num(*QO, TEXT("W"), 1.0)).GetNormalized());
					}
					const TSharedPtr<FJsonObject>* SO = nullptr;
					if ((*OO)->TryGetObjectField(TEXT("Scale3D"), SO))
					{
						S->Offset.SetScale3D(Vec(*OO, TEXT("Scale3D")));
					}
				}
				S->bUseAbsoluteRotation = Bool(Pr, TEXT("UseAbsoluteRotation"), false);
				S->bApplyOffsetAfterFindGround = Bool(Pr, TEXT("bApplyOffsetAfterFindGround"), false);
				S->bRealTimeGround = Bool(Pr, TEXT("bRealTimeGround"), false);
				S->bEnabled = Bool(Pr, TEXT("Enabled"), true);
				N.Obj = S;
			}
			R += FString::Printf(TEXT("  + %.4f dur %.4f track %d @%s%s\n"), N.T, N.D, N.Track, *Sock, *Desc);
			News.Add(N);
		}
	}

	int32 Removed = 0;
	const bool bHasOld = Anim->Notifies.ContainsByPredicate([](const FAnimNotifyEvent& E)
	{
		return E.NotifyStateClass && E.NotifyStateClass->IsA<UROPAnimNotifyState_TimedGroundSkillFx>();
	});
	if (bApply && (News.Num() > 0 || bHasOld))
	{
		Anim->Modify();
		for (int32 i = Anim->Notifies.Num() - 1; i >= 0; --i)
		{
			if (Anim->Notifies[i].NotifyStateClass && Anim->Notifies[i].NotifyStateClass->IsA<UROPAnimNotifyState_TimedGroundSkillFx>())
			{
				Anim->Notifies.RemoveAt(i);
				Removed++;
			}
		}
		for (const FNew& N : News)
		{
			FAnimNotifyEvent& E = Anim->Notifies.AddDefaulted_GetRef();
			E.NotifyStateClass = Cast<UAnimNotifyState>(N.Obj);
			E.NotifyName = FName(N.Obj->GetClass()->GetName());
			E.Guid = FGuid::NewGuid();
			E.TrackIndex = Anim->AnimNotifyTracks.IsValidIndex(N.Track) ? N.Track : 0;
			E.Link(Anim, (float)N.T, N.Slot);
			E.TriggerTimeOffset = (float)N.TO;
			E.SetDuration((float)N.D);
			E.EndLink.Link(Anim, (float)(N.T + N.D), N.Slot);
			E.EndTriggerTimeOffset = (float)N.ETO;
		}
		Anim->RefreshCacheData();
		Anim->PostEditChange();
		Anim->MarkPackageDirty();
	}
	R += FString::Printf(TEXT("  ground notifies: %d to add, %d removed, %d skipped (no system built)\n"), News.Num(), Removed, Skipped);
	return R;
}

namespace ROPNiagaraImport
{
	FString EnumTail(const FString& S)
	{
		const int32 C = S.Find(TEXT("::"));
		return C >= 0 ? S.Mid(C + 2) : S;
	}

	void ReadFade(const TSharedPtr<FJsonObject>& Pr, const TCHAR* Field, FROPLoopSoundFade& Out)
	{
		const TSharedPtr<FJsonObject>* O = nullptr;
		if (!Pr->TryGetObjectField(Field, O))
		{
			return;
		}
		Out.bUseFade = Bool(*O, TEXT("bUseFade"), false);
		Out.FadeDuration = (float)Num(*O, TEXT("FadeDuration"), 0.0);
		Out.FadeVolumeLevel = (float)Num(*O, TEXT("FadeVolumeLevel"), 1.0);
		FString Curve;
		if ((*O)->TryGetStringField(TEXT("FadeCurve"), Curve))
		{
			const int64 V = StaticEnum<EAudioFaderCurve>()->GetValueByNameString(EnumTail(Curve));
			if (V != INDEX_NONE)
			{
				Out.FadeCurve = (EAudioFaderCurve)V;
			}
		}
	}

	// a field that is either one enum string or an array of them (FModel writes a one-element array as a plain string)
	void NameListLoose(const TSharedPtr<FJsonObject>& O, const TCHAR* F, TArray<FName>& Out)
	{
		FString One;
		if (O.IsValid() && O->TryGetStringField(F, One))
		{
			Out.Add(FName(EnumTail(One)));
			return;
		}
		NameList(O, F, Out);
	}
}

FString UROPAnimNotifyEditorLibrary::ImportTrailAndLoopSoundNotifiesFromFModel(UAnimSequenceBase* Anim, const FString& JsonPath, bool bApply)
{
	using namespace ROPNiagaraImport;
	if (!Anim)
	{
		return TEXT("no animation");
	}
	FString Text;
	TArray<TSharedPtr<FJsonValue>> Root;
	if (!FFileHelper::LoadFileToString(Text, *JsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
	{
		return TEXT("cannot read ") + JsonPath;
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
	FString R = FString::Printf(TEXT("%s%s\n"), *Anim->GetName(), bApply ? TEXT(" (apply)") : TEXT(" (dry)"));
	int32 TrackOffset = 0;
	if (!FindOriginalTrackOffset(Anim, *PP, TrackOffset, R))
	{
		return R;
	}

	TArray<FNew> News;
	int32 Skipped = 0, Trails = 0, Loops = 0;
	const TArray<TSharedPtr<FJsonValue>>* NA = nullptr;
	if ((*PP)->TryGetArrayField(TEXT("Notifies"), NA))
	{
		for (const TSharedPtr<FJsonValue>& NV : *NA)
		{
			const TSharedPtr<FJsonObject> NO = NV->AsObject();
			const TSharedPtr<FJsonObject>* Ref = nullptr;
			if (!NO->TryGetObjectField(TEXT("NotifyStateClass"), Ref))
			{
				continue;
			}
			const FString Type = TypeOfRef(*Ref);
			const bool bCommonTrail = Type == TEXT("LAnimNotifyState_CommonTrail");
			const bool bEngineTrail = Type == TEXT("AnimNotifyState_Trail");
			if (!bCommonTrail && !bEngineTrail && Type != TEXT("LAnimNotifyState_PlayLoopSound"))
			{
				continue;
			}
			const TSharedPtr<FJsonObject>* Exp = ByName.Find(ShortRef(*Ref));
			const TSharedPtr<FJsonObject>* EP = nullptr;
			if (!Exp || !(*Exp)->TryGetObjectField(TEXT("Properties"), EP))
			{
				continue;
			}
			const TSharedPtr<FJsonObject> Pr = *EP;
			if (!IsEnabledInOrig(Pr))
			{
				continue;
			}
			FNew N;
			N.bState = true;
			N.Track = TrackOffset + (int32)Num(NO, TEXT("TrackIndex"));
			N.Slot = (int32)Num(NO, TEXT("SlotIndex"));
			N.T = Num(NO, TEXT("LinkValue"));
			N.D = Num(NO, TEXT("Duration"));
			N.TO = Num(NO, TEXT("TriggerTimeOffset"));
			N.ETO = Num(NO, TEXT("EndTriggerTimeOffset"));

			if (bEngineTrail)
			{
				const TSharedPtr<FJsonObject>* SRef = nullptr;
				const FString SysPath = Pr->TryGetObjectField(TEXT("PSTemplate"), SRef) ? GamePathOf(*SRef) : FString();
				if (SysPath.IsEmpty())
				{
					continue;
				}
				FString FirstSock, SecondSock;
				Pr->TryGetStringField(TEXT("FirstSocketName"), FirstSock);
				Pr->TryGetStringField(TEXT("SecondSocketName"), SecondSock);
				const FString SockPair = SecondSock.IsEmpty() ? FirstSock : (FirstSock + TEXT("~") + SecondSock);
				UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *SysPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Sys)
				{
					Skipped++;
					R += FString::Printf(TEXT("  skip trail: %.3f @%s [%s (not built)]\n"), N.T, *SockPair, *FPaths::GetBaseFilename(SysPath));
					continue;
				}
				if (bApply)
				{
					UROPAnimNotifyState_CommonTrail* S = NewObject<UROPAnimNotifyState_CommonTrail>(Anim, NAME_None, RF_Transactional);
					S->MeshSelectionType = EROPMeshSelectionType::Character;
					S->SocketNameOverride = FName(*SockPair);
					S->TrailList.Add(EROPTrailConditionType::Normal, Sys);
					N.Obj = S;
				}
				Trails++;
				R += FString::Printf(TEXT("  + trail %.4f dur %.4f track %d @%s [%s]\n"), N.T, N.D, N.Track, *SockPair, *Sys->GetName());
			}
			else if (bCommonTrail)
			{
				FString SelText;
				Pr->TryGetStringField(TEXT("MeshSelectionType"), SelText);
				EROPMeshSelectionType Sel = EROPMeshSelectionType::Weapon;
				if (!SelText.IsEmpty())
				{
					const int64 V = StaticEnum<EROPMeshSelectionType>()->GetValueByNameString(EnumTail(SelText));
					if (V != INDEX_NONE)
					{
						Sel = (EROPMeshSelectionType)V;
					}
				}
				TMap<EROPTrailConditionType, TObjectPtr<UNiagaraSystem>> List;
				FString Desc;
				const TArray<TSharedPtr<FJsonValue>>* LA = nullptr;
				if (Pr->TryGetArrayField(TEXT("TrailList"), LA))
				{
					for (const TSharedPtr<FJsonValue>& LV : *LA)
					{
						const TSharedPtr<FJsonObject> LO = LV->AsObject();
						FString Key;
						LO->TryGetStringField(TEXT("Key"), Key);
						const int64 KV = StaticEnum<EROPTrailConditionType>()->GetValueByNameString(EnumTail(Key));
						const TSharedPtr<FJsonObject>* SRef = nullptr;
						const FString SysPath = LO->TryGetObjectField(TEXT("Value"), SRef) ? GamePathOf(*SRef) : FString();
						UNiagaraSystem* Sys = SysPath.IsEmpty() ? nullptr : LoadObject<UNiagaraSystem>(nullptr, *SysPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
						Desc += FString::Printf(TEXT(" [%s %s%s]"), *EnumTail(Key), *FPaths::GetBaseFilename(SysPath), Sys ? TEXT("") : TEXT(" (not built)"));
						if (Sys && KV != INDEX_NONE)
						{
							List.Add((EROPTrailConditionType)KV, Sys);
						}
					}
				}
				if (List.Num() == 0)
				{
					Skipped++;
					R += FString::Printf(TEXT("  skip trail: %.3f%s\n"), N.T, *Desc);
					continue;
				}
				if (bApply)
				{
					UROPAnimNotifyState_CommonTrail* S = NewObject<UROPAnimNotifyState_CommonTrail>(Anim, NAME_None, RF_Transactional);
					S->MeshSelectionType = Sel;
					S->TrailList = MoveTemp(List);
					N.Obj = S;
				}
				Trails++;
				R += FString::Printf(TEXT("  + trail %.4f dur %.4f track %d %s%s\n"), N.T, N.D, N.Track,
					*StaticEnum<EROPMeshSelectionType>()->GetNameStringByValue((int64)Sel), *Desc);
			}
			else
			{
				const TSharedPtr<FJsonObject>* SRef = nullptr;
				const FString SndPath = Pr->TryGetObjectField(TEXT("Sound"), SRef) ? GamePathOf(*SRef) : FString();
				USoundBase* Snd = SndPath.IsEmpty() ? nullptr : LoadObject<USoundBase>(nullptr, *SndPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
				FString Attach;
				Pr->TryGetStringField(TEXT("AttachName"), Attach);
				if (!Snd)
				{
					Skipped++;
					R += FString::Printf(TEXT("  skip loop sound: %.3f %s (not in project)\n"), N.T, *FPaths::GetBaseFilename(SndPath));
					continue;
				}
				if (bApply)
				{
					UROPAnimNotifyState_PlayLoopSound* S = NewObject<UROPAnimNotifyState_PlayLoopSound>(Anim, NAME_None, RF_Transactional);
					S->Sound = Snd;
					S->VolumeMultiplier = (float)Num(Pr, TEXT("VolumeMultiplier"), 1.0);
					S->PitchMultiplier = (float)Num(Pr, TEXT("PitchMultiplier"), 1.0);
					S->bFollow = Bool(Pr, TEXT("bFollow"), false);
					S->AttachName = FName(Attach);
					ReadFade(Pr, TEXT("FadeIn"), S->FadeIn);
					ReadFade(Pr, TEXT("FadeOut"), S->FadeOut);
					S->bPlayFadeInWhenAttached = Bool(Pr, TEXT("bPlayFadeInWhenAttached"), false);
					NameListLoose(Pr, TEXT("EnableWhenWeaponInListBroken"), S->EnableWhenWeaponInListBroken);
					NameListLoose(Pr, TEXT("DisableWhenWeaponInListBroken"), S->DisableWhenWeaponInListBroken);
					N.Obj = S;
				}
				Loops++;
				R += FString::Printf(TEXT("  + loop sound %.4f dur %.4f track %d %s @%s\n"), N.T, N.D, N.Track, *Snd->GetName(), *Attach);
			}
			News.Add(N);
		}
	}

	int32 Removed = 0;
	// nothing to add and nothing to remove -> leave the asset untouched (otherwise every montage in a folder run gets dirty)
	const bool bHasOld = Anim->Notifies.ContainsByPredicate([](const FAnimNotifyEvent& E)
	{
		return E.NotifyStateClass && (E.NotifyStateClass->IsA<UROPAnimNotifyState_CommonTrail>() || E.NotifyStateClass->IsA<UROPAnimNotifyState_PlayLoopSound>());
	});
	if (bApply && (News.Num() > 0 || bHasOld))
	{
		Anim->Modify();
		for (int32 i = Anim->Notifies.Num() - 1; i >= 0; --i)
		{
			const UAnimNotifyState* S = Anim->Notifies[i].NotifyStateClass;
			if (S && (S->IsA<UROPAnimNotifyState_CommonTrail>() || S->IsA<UROPAnimNotifyState_PlayLoopSound>()))
			{
				Anim->Notifies.RemoveAt(i);
				Removed++;
			}
		}
		for (const FNew& N : News)
		{
			FAnimNotifyEvent& E = Anim->Notifies.AddDefaulted_GetRef();
			E.NotifyStateClass = Cast<UAnimNotifyState>(N.Obj);
			E.NotifyName = FName(N.Obj->GetClass()->GetName());
			E.Guid = FGuid::NewGuid();
			E.TrackIndex = Anim->AnimNotifyTracks.IsValidIndex(N.Track) ? N.Track : 0;
			E.Link(Anim, (float)N.T, N.Slot);
			E.TriggerTimeOffset = (float)N.TO;
			E.SetDuration((float)N.D);
			E.EndLink.Link(Anim, (float)(N.T + N.D), N.Slot);
			E.EndTriggerTimeOffset = (float)N.ETO;
		}
		Anim->RefreshCacheData();
		Anim->PostEditChange();
		Anim->MarkPackageDirty();
	}
	R += FString::Printf(TEXT("  trail/loop notifies: %d to add (trail %d, loop sound %d), %d removed, %d skipped\n"), News.Num(), Trails, Loops, Removed, Skipped);
	return R;
}
