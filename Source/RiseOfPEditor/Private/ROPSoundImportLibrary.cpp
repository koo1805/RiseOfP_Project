#include "ROPSoundImportLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "EdGraph/EdGraphNode.h"
#include "FileHelpers.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/ScopedSlowTask.h"
#include "ROPEditorSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundCue.h"
#include "Sound/SoundNode.h"
#include "Sound/SoundNodeMixer.h"
#include "Sound/SoundNodeRandom.h"
#include "Sound/SoundNodeWavePlayer.h"
#include "Sound/SoundWave.h"
#include "UObject/Package.h"
#include "UObject/UObjectGlobals.h"

namespace ROPSound
{
	static const TCHAR* GamePrefix = TEXT("LiesofP/Content/");

	static FString JsonFile(const FString& GamePath)
	{
		const UROPEditorSettings* S = GetDefault<UROPEditorSettings>();
		return FPaths::Combine(S->FModelContentRoot.Path, GamePath.Mid(6) + TEXT(".json"));  // drop "/Game/"
	}

	static bool LoadExports(const FString& GamePath, TArray<TSharedPtr<FJsonValue>>& Out)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *JsonFile(GamePath)))
		{
			return false;
		}
		return FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Out);
	}

	/** "LiesofP/Content/SD/A/B.3" -> package "/Game/SD/A/B" (empty if not a game path) and the export index 3 */
	static FString RefPackage(const FString& ObjectPath, int32* OutIndex = nullptr)
	{
		FString P = ObjectPath;
		int32 Dot;
		if (P.FindLastChar(TEXT('.'), Dot))
		{
			if (OutIndex)
			{
				*OutIndex = FCString::Atoi(*P.Mid(Dot + 1));
			}
			P.LeftInline(Dot);
		}
		if (!P.RemoveFromStart(GamePrefix))
		{
			return FString();
		}
		return TEXT("/Game/") + P;
	}

	/** "SoundClass'SE_PC'" -> "SoundClass" */
	static FString RefClass(const FString& ObjectName)
	{
		int32 Q;
		return ObjectName.FindChar(TEXT('\''), Q) ? ObjectName.Left(Q) : FString();
	}

	static FString ObjectPathOf(const FString& Package)
	{
		return Package + TEXT(".") + FPackageName::GetShortName(Package);
	}

	/** FModel reference objects -> path strings, "EEnum::Value" -> "Value" (UEnum accepts the short name for every enum form). */
	static TSharedPtr<FJsonValue> Convert(const TSharedPtr<FJsonValue>& V)
	{
		if (!V.IsValid())
		{
			return V;
		}
		switch (V->Type)
		{
		case EJson::Object:
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FString Path, Name;
			if (O->TryGetStringField(TEXT("ObjectPath"), Path) && O->TryGetStringField(TEXT("ObjectName"), Name))
			{
				const FString Pkg = RefPackage(Path);
				return MakeShared<FJsonValueString>(Pkg.IsEmpty() ? FString() : ObjectPathOf(Pkg));
			}
			if (O->TryGetStringField(TEXT("AssetPathName"), Path))
			{
				return MakeShared<FJsonValueString>(Path);
			}
			TSharedPtr<FJsonObject> N = MakeShared<FJsonObject>();
			for (const TPair<FString, TSharedPtr<FJsonValue>>& F : O->Values)
			{
				N->SetField(F.Key, Convert(F.Value));
			}
			return MakeShared<FJsonValueObject>(N);
		}
		case EJson::Array:
		{
			TArray<TSharedPtr<FJsonValue>> A;
			for (const TSharedPtr<FJsonValue>& E : V->AsArray())
			{
				A.Add(Convert(E));
			}
			return MakeShared<FJsonValueArray>(A);
		}
		case EJson::String:
		{
			const FString S = V->AsString();
			int32 C = S.Find(TEXT("::"));
			if (C != INDEX_NONE && S.StartsWith(TEXT("E")) && !S.Contains(TEXT("/")))
			{
				return MakeShared<FJsonValueString>(S.Mid(C + 2));
			}
			return V;
		}
		default:
			return V;
		}
	}

	/** Copies the JSON fields onto the object's properties one by one (a failing field does not stop the others). */
	static void Apply(UObject* Obj, const TSharedPtr<FJsonObject>& Props, const TSet<FString>& Skip, TArray<FString>& Notes)
	{
		if (!Props.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& F : Props->Values)
		{
			if (Skip.Contains(F.Key))
			{
				continue;
			}
			FProperty* P = FindFProperty<FProperty>(Obj->GetClass(), *F.Key);
			if (!P)
			{
				Notes.Add(TEXT("no property ") + F.Key);
				continue;
			}
			if (!FJsonObjectConverter::JsonValueToUProperty(Convert(F.Value), P, P->ContainerPtrToValuePtr<void>(Obj), 0, 0))
			{
				Notes.Add(TEXT("could not set ") + F.Key);
			}
		}
	}

	static TSharedPtr<FJsonObject> MainExport(const TArray<TSharedPtr<FJsonValue>>& Exports, const FString& Name)
	{
		for (const TSharedPtr<FJsonValue>& V : Exports)
		{
			const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
			FString N;
			if (O.IsValid() && O->TryGetStringField(TEXT("Name"), N) && N == Name)
			{
				return O;
			}
		}
		return Exports.Num() && Exports[0].IsValid() ? Exports[0]->AsObject() : nullptr;
	}

	/** SoundClass / SoundMix / SoundAttenuation / SoundConcurrency packages referenced anywhere in the JSON value. */
	static void CollectRefs(const TSharedPtr<FJsonValue>& V, TSet<FString>& Out, TSet<FString>& Unsupported)
	{
		if (!V.IsValid())
		{
			return;
		}
		if (V->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& E : V->AsArray())
			{
				CollectRefs(E, Out, Unsupported);
			}
		}
		else if (V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FString Path, Name;
			if (O->TryGetStringField(TEXT("ObjectPath"), Path) && O->TryGetStringField(TEXT("ObjectName"), Name))
			{
				const FString Pkg = RefPackage(Path);
				const FString Cls = RefClass(Name);
				if (!Pkg.IsEmpty() && Pkg.StartsWith(TEXT("/Game/SD/")))
				{
					if (Cls == TEXT("SoundClass") || Cls == TEXT("SoundMix") || Cls == TEXT("SoundAttenuation") || Cls == TEXT("SoundConcurrency"))
					{
						Out.Add(Pkg);
					}
					else if (Cls != TEXT("SoundWave") && !Cls.StartsWith(TEXT("SoundNode")) && Cls != TEXT("SoundCue"))
					{
						Unsupported.Add(Cls + TEXT(" ") + Pkg);
					}
				}
				return;
			}
			for (const TPair<FString, TSharedPtr<FJsonValue>>& F : O->Values)
			{
				CollectRefs(F.Value, Out, Unsupported);
			}
		}
	}

	static UObject* CreateAsset(const FString& GamePath, UClass* Class, bool bReplace, bool& bExisted)
	{
		const FString Name = FPackageName::GetShortName(GamePath);
		UPackage* Pkg = CreatePackage(*GamePath);
		Pkg->FullyLoad();
		UObject* Old = StaticFindObject(UObject::StaticClass(), Pkg, *Name);
		bExisted = Old != nullptr;
		if (Old && (!bReplace || Old->GetClass() != USoundCue::StaticClass()))
		{
			return Old->GetClass() == Class ? Old : nullptr;
		}
		if (Old)  // cue rebuilt from scratch: move the old one out of the way
		{
			Old->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
		}
		UObject* Obj = NewObject<UObject>(Pkg, Class, *Name, RF_Public | RF_Standalone | RF_Transactional);
		FAssetRegistryModule::AssetCreated(Obj);
		return Obj;
	}

	static void Save(UObject* Obj)
	{
		Obj->MarkPackageDirty();
		UEditorLoadingAndSavingUtils::SavePackages({ Obj->GetPackage() }, false);
	}

	/** SoundCue: nodes from the export array, linked by export index, then the cue's own properties. */
	static FString BuildCue(USoundCue* Cue, const TArray<TSharedPtr<FJsonValue>>& Exports, const TSharedPtr<FJsonObject>& Main)
	{
		TArray<FString> Notes;
		TMap<int32, USoundNode*> Nodes;
		Cue->CreateGraph();  // editor graph (no-op when it exists); ConstructSoundNode adds a graph node per sound node
		for (int32 i = 0; i < Exports.Num(); ++i)
		{
			const TSharedPtr<FJsonObject> E = Exports[i].IsValid() ? Exports[i]->AsObject() : nullptr;
			FString Type;
			if (!E.IsValid() || !E->TryGetStringField(TEXT("Type"), Type) || !Type.StartsWith(TEXT("SoundNode")))
			{
				continue;
			}
			UClass* C = FindFirstObject<UClass>(*Type, EFindFirstObjectOptions::ExactClass);
			if (!C || !C->IsChildOf(USoundNode::StaticClass()))
			{
				Notes.Add(TEXT("unknown node ") + Type);
				continue;
			}
			// not ConstructSoundNode: that creates the graph node (with default input pins) right away, and changing
			// ChildNodes afterwards trips "InputPins.Num() == SoundNode->ChildNodes.Num()" in LinkGraphNodesFromSoundNodes.
			// The graph nodes are set up below, after the children are known.
			USoundNode* N = NewObject<USoundNode>(Cue, C, NAME_None, RF_Transactional);
#if WITH_EDITORONLY_DATA
			Cue->AllNodes.Add(N);
#endif
			Nodes.Add(i, N);
		}
		auto NodeOf = [&](const TSharedPtr<FJsonValue>& Ref) -> USoundNode*
		{
			FString Path;
			if (!Ref.IsValid() || Ref->Type != EJson::Object || !Ref->AsObject()->TryGetStringField(TEXT("ObjectPath"), Path))
			{
				return nullptr;
			}
			int32 Index = -1;
			RefPackage(Path, &Index);
			USoundNode** N = Nodes.Find(Index);
			return N ? *N : nullptr;
		};
		static const TSet<FString> NodeSkip = { TEXT("ChildNodes") };
		for (const TPair<int32, USoundNode*>& It : Nodes)
		{
			const TSharedPtr<FJsonObject> E = Exports[It.Key]->AsObject();
			const TSharedPtr<FJsonObject>* PP = nullptr;
			TSharedPtr<FJsonObject> Props = E->TryGetObjectField(TEXT("Properties"), PP) ? *PP : MakeShared<FJsonObject>();
			USoundNode* N = It.Value;
			const TArray<TSharedPtr<FJsonValue>>* Children = nullptr;
			TArray<USoundNode*> Kids;
			if (Props->TryGetArrayField(TEXT("ChildNodes"), Children))
			{
				for (const TSharedPtr<FJsonValue>& R : *Children)
				{
					Kids.Add(NodeOf(R));
				}
			}
			N->SetChildNodes(Kids);  // virtual: random / mixer resize their per-child arrays
			Apply(N, Props, NodeSkip, Notes);
			if (USoundNodeWavePlayer* W = Cast<USoundNodeWavePlayer>(N))
			{
				FString WavePath;
				const TSharedPtr<FJsonObject>* Ptr = nullptr;
				if (Props->TryGetObjectField(TEXT("SoundWaveAssetPtr"), Ptr) && (*Ptr)->TryGetStringField(TEXT("AssetPathName"), WavePath))
				{
					USoundWave* Wave = LoadObject<USoundWave>(nullptr, *WavePath);
					if (Wave)
					{
						W->SetSoundWave(Wave);
					}
					else
					{
						Notes.Add(TEXT("wave missing ") + WavePath);
					}
				}
			}
			else if (USoundNodeRandom* R = Cast<USoundNodeRandom>(N))
			{
				// FixWeightsArray / FixHasBeenUsedArray are not exported (MinimalAPI); PostLoad runs them on reload
				while (R->Weights.Num() < R->ChildNodes.Num())
				{
					R->Weights.Add(1.f);
				}
				R->Weights.SetNum(R->ChildNodes.Num());
			}
			else if (USoundNodeMixer* M = Cast<USoundNodeMixer>(N))
			{
				while (M->InputVolume.Num() < M->ChildNodes.Num())
				{
					M->InputVolume.Add(1.f);
				}
				M->InputVolume.SetNum(M->ChildNodes.Num());
			}
		}
		const TSharedPtr<FJsonObject>* MP = nullptr;
		const TSharedPtr<FJsonObject> CueProps = Main->TryGetObjectField(TEXT("Properties"), MP) ? *MP : MakeShared<FJsonObject>();
		const TSharedPtr<FJsonValue> First = CueProps->TryGetField(TEXT("FirstNode"));
		Cue->FirstNode = NodeOf(First);
		static const TSet<FString> CueSkip = { TEXT("FirstNode"), TEXT("AllNodes"), TEXT("Duration"), TEXT("MaxDistance"),
			TEXT("bHasDelayNode"), TEXT("bHasConcatenatorNode"), TEXT("bHasPlayWhenSilent"), TEXT("TotalSamples"),
			TEXT("bHasAttenuationNode"), TEXT("bHasAttenuationNodeWithOverride"), TEXT("bHasVirtualizeWhenSilent") };
		Apply(Cue, CueProps, CueSkip, Notes);

		// graph nodes now (input pins = ChildNodes.Num())
		for (const TPair<int32, USoundNode*>& It : Nodes)
		{
			Cue->SetupSoundNode(It.Value, false);
		}

		// simple left-to-right layout by depth
		TMap<USoundNode*, int32> Depth;
		TArray<USoundNode*> Queue;
		if (Cue->FirstNode)
		{
			Depth.Add(Cue->FirstNode, 1);
			Queue.Add(Cue->FirstNode);
		}
		TMap<int32, int32> RowsAtDepth;
		for (int32 q = 0; q < Queue.Num(); ++q)
		{
			USoundNode* N = Queue[q];
			const int32 D = Depth[N];
			int32& Row = RowsAtDepth.FindOrAdd(D);
#if WITH_EDITORONLY_DATA
			if (N->GraphNode)
			{
				N->GraphNode->NodePosX = -320 * D;
				N->GraphNode->NodePosY = 140 * Row;
			}
#endif
			++Row;
			for (USoundNode* C : N->ChildNodes)
			{
				if (C && !Depth.Contains(C))
				{
					Depth.Add(C, D + 1);
					Queue.Add(C);
				}
			}
		}
		Cue->LinkGraphNodesFromSoundNodes();
		Cue->CacheAggregateValues();
		Cue->PostEditChange();
		FString Out = FString::Printf(TEXT("nodes %d duration %.3f"), Nodes.Num(), Cue->GetDuration());
		if (!Cue->FirstNode)
		{
			Out += TEXT(" NO FIRST NODE");
		}
		if (Notes.Num())
		{
			Out += TEXT(" | ") + FString::Join(Notes, TEXT("; "));
		}
		return Out;
	}
}

int32 UROPSoundImportLibrary::ImportFModelSoundAssets(const TArray<FString>& GamePaths, bool bReplaceExisting, FString& OutReport)
{
	using namespace ROPSound;
	TArray<FString> Lines;
	TMap<FString, TArray<TSharedPtr<FJsonValue>>> Json;
	TSet<FString> Unsupported;

	// closure of the referenced class / mix / attenuation / concurrency assets
	TArray<FString> Order;
	TSet<FString> Seen;
	TArray<FString> Stack = GamePaths;
	while (Stack.Num())
	{
		const FString P = Stack.Pop();
		if (Seen.Contains(P))
		{
			continue;
		}
		Seen.Add(P);
		TArray<TSharedPtr<FJsonValue>>& Ex = Json.Add(P);
		if (!LoadExports(P, Ex))
		{
			Lines.Add(TEXT("NOJSON ") + P);
			continue;
		}
		Order.Add(P);
		TSet<FString> Refs;
		for (const TSharedPtr<FJsonValue>& V : Ex)
		{
			const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
			if (O.IsValid())
			{
				CollectRefs(O->TryGetField(TEXT("Properties")), Refs, Unsupported);
			}
		}
		for (const FString& R : Refs)
		{
			if (!Seen.Contains(R))
			{
				Stack.Add(R);
			}
		}
	}

	auto TypeOf = [&](const FString& P) -> FString
	{
		const TSharedPtr<FJsonObject> M = MainExport(Json[P], FPackageName::GetShortName(P));
		FString T;
		if (M.IsValid())
		{
			M->TryGetStringField(TEXT("Type"), T);
		}
		return T;
	};

	int32 Built = 0;
	FScopedSlowTask Task(Order.Num() * 2.f, NSLOCTEXT("RiseOfP", "SoundImport", "Building sound assets"));
	Task.MakeDialog(true);

	// pass 1: create the non-cue assets (empty) so that every reference can be resolved; pass 2: their properties
	TMap<FString, UObject*> Created;
	TSet<FString> Fresh;
	for (const FString& P : Order)
	{
		Task.EnterProgressFrame(1.f, FText::FromString(FPackageName::GetShortName(P)));
		const FString T = TypeOf(P);
		if (T == TEXT("SoundCue"))
		{
			continue;
		}
		UClass* C = FindFirstObject<UClass>(*T, EFindFirstObjectOptions::ExactClass);
		if (!C)
		{
			Lines.Add(FString::Printf(TEXT("SKIP %s: unknown type %s"), *P, *T));
			continue;
		}
		bool bExisted = false;
		UObject* Obj = CreateAsset(P, C, bReplaceExisting, bExisted);
		if (!Obj)
		{
			Lines.Add(FString::Printf(TEXT("FAIL %s: existing asset of another class"), *P));
			continue;
		}
		if (bExisted && !bReplaceExisting)
		{
			Lines.Add(TEXT("EXISTS ") + P);
			continue;
		}
		Created.Add(P, Obj);
		Fresh.Add(P);
	}
	for (const TPair<FString, UObject*>& It : Created)
	{
		TArray<FString> Notes;
		const TSharedPtr<FJsonObject> M = MainExport(Json[It.Key], FPackageName::GetShortName(It.Key));
		const TSharedPtr<FJsonObject>* PP = nullptr;
		if (M.IsValid() && M->TryGetObjectField(TEXT("Properties"), PP))
		{
			Apply(It.Value, *PP, {}, Notes);
		}
		It.Value->PostEditChange();
		Save(It.Value);
		++Built;
		Lines.Add(FString::Printf(TEXT("OK %s %s%s"), *It.Value->GetClass()->GetName(), *It.Key,
			Notes.Num() ? *(TEXT(" | ") + FString::Join(Notes, TEXT("; "))) : TEXT("")));
	}

	// pass 3: cues
	for (const FString& P : Order)
	{
		Task.EnterProgressFrame(1.f, FText::FromString(FPackageName::GetShortName(P)));
		if (TypeOf(P) != TEXT("SoundCue"))
		{
			continue;
		}
		bool bExisted = false;
		UObject* Obj = CreateAsset(P, USoundCue::StaticClass(), bReplaceExisting, bExisted);
		if (bExisted && !bReplaceExisting)
		{
			Lines.Add(TEXT("EXISTS ") + P);
			continue;
		}
		USoundCue* Cue = Cast<USoundCue>(Obj);
		if (!Cue)
		{
			Lines.Add(TEXT("FAIL ") + P);
			continue;
		}
		const FString R = BuildCue(Cue, Json[P], MainExport(Json[P], FPackageName::GetShortName(P)));
		Save(Cue);
		++Built;
		Lines.Add(FString::Printf(TEXT("OK SoundCue %s %s"), *P, *R));
	}
	for (const FString& U : Unsupported)
	{
		Lines.Add(TEXT("UNSUPPORTED ") + U);
	}
	OutReport = FString::Join(Lines, TEXT("\n"));
	return Built;
}

FString UROPSoundImportLibrary::ApplyFModelProperties(UObject* Target, const FString& PropertiesJson, const TArray<FString>& Skip)
{
	if (!Target)
	{
		return TEXT("no target");
	}
	TSharedPtr<FJsonObject> Props;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PropertiesJson), Props) || !Props.IsValid())
	{
		return TEXT("bad json");
	}
	TArray<FString> Notes;
	Target->Modify();
	ROPSound::Apply(Target, Props, TSet<FString>(Skip), Notes);
	Target->PostEditChange();
	return FString::Join(Notes, TEXT("; "));
}
