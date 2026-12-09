#include "ROPWidgetImportLibrary.h"

#include "Animation/WidgetAnimation.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Channels/MovieSceneBoolChannel.h"
#include "Channels/MovieSceneByteChannel.h"
#include "Channels/MovieSceneDoubleChannel.h"
#include "Channels/MovieSceneFloatChannel.h"
#include "Channels/MovieSceneIntegerChannel.h"
#include "Components/PanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Button.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/ListViewBase.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "Animation/MovieSceneWidgetMaterialTrack.h"
#include "Sections/MovieSceneParameterSection.h"
#include "Channels/MovieSceneChannelProxy.h"
#include "Dom/JsonObject.h"
#include "FileHelpers.h"
#include "JsonObjectConverter.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "MovieScene.h"
#include "MovieSceneSection.h"
#include "MovieSceneTrack.h"
#include "ROPEditorSettings.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tracks/MovieScenePropertyTrack.h"
#include "UObject/Package.h"
#include "WidgetBlueprint.h"

namespace ROPWidgetImport
{
	static const TCHAR* GamePrefix = TEXT("LiesofP/Content/");

	using FExports = TArray<TSharedPtr<FJsonValue>>;

	/** "LiesofP/Content/UI/A/B.13" -> "/Game/UI/A/B" (empty when not a game path), OutIndex = 13 */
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

	/** "Texture2D'UIT_Gauge_Fill'" -> class "Texture2D", leaf "UIT_Gauge_Fill" ("A:B.C" -> "C") */
	static void SplitRefName(const FString& ObjectName, FString& OutClass, FString& OutLeaf)
	{
		int32 Q = INDEX_NONE;
		if (!ObjectName.FindChar(TEXT('\''), Q))
		{
			OutClass.Reset();
			OutLeaf = ObjectName;
			return;
		}
		OutClass = ObjectName.Left(Q);
		FString Inner = ObjectName.Mid(Q + 1);
		Inner.RemoveFromEnd(TEXT("'"));
		int32 Cut = INDEX_NONE;
		const int32 Dot = Inner.Find(TEXT("."), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		const int32 Col = Inner.Find(TEXT(":"), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
		Cut = FMath::Max(Dot, Col);
		OutLeaf = Cut == INDEX_NONE ? Inner : Inner.Mid(Cut + 1);
	}

	/** "WidgetBlueprintGeneratedClass'LiesofP/Content/UI/Widget/HUD/X.X_C'" -> "/Game/UI/Widget/HUD/X" */
	static FString WidgetClassPackage(const FString& ClassField)
	{
		if (!ClassField.StartsWith(TEXT("WidgetBlueprintGeneratedClass'")))
		{
			return FString();
		}
		FString Inner = ClassField.Mid(30);
		Inner.RemoveFromEnd(TEXT("'"));
		return RefPackage(Inner);
	}

	static bool IsWidgetPackage(const FString& Pkg)
	{
		return Pkg.StartsWith(TEXT("/Game/UI/Widget/"));
	}

	static FString JsonFile(const FString& GamePath)
	{
		const UROPEditorSettings* S = GetDefault<UROPEditorSettings>();
		return FPaths::Combine(S->FModelContentRoot.Path, GamePath.Mid(6) + TEXT(".json"));
	}

	static TSharedPtr<FJsonObject> Obj(const TSharedPtr<FJsonValue>& V)
	{
		return V.IsValid() && V->Type == EJson::Object ? V->AsObject() : nullptr;
	}

	static TSharedPtr<FJsonObject> Props(const TSharedPtr<FJsonObject>& E)
	{
		const TSharedPtr<FJsonObject>* P = nullptr;
		return E.IsValid() && E->TryGetObjectField(TEXT("Properties"), P) ? *P : MakeShared<FJsonObject>();
	}

	static FString Str(const TSharedPtr<FJsonObject>& O, const TCHAR* Field)
	{
		FString S;
		if (O.IsValid())
		{
			O->TryGetStringField(Field, S);
		}
		return S;
	}

	/** Package existence cache, cleared at the start of every library call (assets may be imported between calls). */
	static TMap<FString, bool>& ExistsCache()
	{
		static TMap<FString, bool> Cache;
		return Cache;
	}

	static bool PackageExists(const FString& Pkg)
	{
		TMap<FString, bool>& Cache = ExistsCache();
		if (const bool* B = Cache.Find(Pkg))
		{
			return *B;
		}
		const bool b = FPackageName::DoesPackageExist(Pkg);
		Cache.Add(Pkg, b);
		return b;
	}

	struct FContext
	{
		FString CurrentPkg;
		TSet<FString> Notes;
		TSet<FString> Missing;
		FString Field;
	};

	/** FModel JSON value -> JSON the converter understands (object refs -> paths, FText -> string, "E::X" -> "X"). */
	static TSharedPtr<FJsonValue> Convert(const TSharedPtr<FJsonValue>& V, FContext& Ctx)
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
				FString Cls, Leaf;
				SplitRefName(Name, Cls, Leaf);
				if (Path.StartsWith(TEXT("/Script/")))
				{
					return MakeShared<FJsonValueString>(Path + TEXT(".") + Leaf);
				}
				const FString Pkg = RefPackage(Path);
				if (Pkg.IsEmpty())
				{
					return MakeShared<FJsonValueNull>();
				}
				if (Pkg == Ctx.CurrentPkg)
				{
					Ctx.Notes.Add(TEXT("internal ref left out: ") + Ctx.Field + TEXT(" (") + Cls + TEXT(")"));
					return MakeShared<FJsonValueNull>();
				}
				if (!PackageExists(Pkg))
				{
					Ctx.Missing.Add(Pkg);
					return MakeShared<FJsonValueNull>();
				}
				return MakeShared<FJsonValueString>(Pkg + TEXT(".") + Leaf);
			}
			if (O->TryGetStringField(TEXT("AssetPathName"), Path))
			{
				FString Pkg = Path;
				int32 Dot;
				if (Pkg.FindChar(TEXT('.'), Dot))
				{
					Pkg.LeftInline(Dot);
				}
				if (Pkg.StartsWith(TEXT("/Game/")) && !PackageExists(Pkg))
				{
					Ctx.Missing.Add(Pkg);
				}
				return MakeShared<FJsonValueString>(Path);
			}
			if (O->HasField(TEXT("Key")) && (O->HasField(TEXT("SourceString")) || O->HasField(TEXT("CultureInvariantString"))))
			{
				FString S;
				if (!O->TryGetStringField(TEXT("LocalizedString"), S) || S.IsEmpty())
				{
					O->TryGetStringField(TEXT("SourceString"), S);
				}
				if (S.IsEmpty())
				{
					O->TryGetStringField(TEXT("CultureInvariantString"), S);
				}
				return MakeShared<FJsonValueString>(S);
			}
			TSharedPtr<FJsonObject> N = MakeShared<FJsonObject>();
			for (const TPair<FString, TSharedPtr<FJsonValue>>& F : O->Values)
			{
				if (F.Key == TEXT("Hex"))
				{
					continue;
				}
				N->SetField(F.Key, Convert(F.Value, Ctx));
			}
			return MakeShared<FJsonValueObject>(N);
		}
		case EJson::Array:
		{
			TArray<TSharedPtr<FJsonValue>> A;
			for (const TSharedPtr<FJsonValue>& E : V->AsArray())
			{
				A.Add(Convert(E, Ctx));
			}
			return MakeShared<FJsonValueArray>(A);
		}
		case EJson::String:
		{
			const FString S = V->AsString();
			const int32 C = S.Find(TEXT("::"));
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

	static void Apply(UObject* Target, const TSharedPtr<FJsonObject>& P, const TSet<FString>& Skip, FContext& Ctx, const FString& What)
	{
		if (!Target || !P.IsValid())
		{
			return;
		}
		for (const TPair<FString, TSharedPtr<FJsonValue>>& F : P->Values)
		{
			if (Skip.Contains(F.Key))
			{
				continue;
			}
			FProperty* Prop = FindFProperty<FProperty>(Target->GetClass(), *F.Key);
			if (!Prop)
			{
				Ctx.Notes.Add(FString::Printf(TEXT("no property %s.%s"), *What, *F.Key));
				continue;
			}
			Ctx.Field = What + TEXT(".") + F.Key;
			if (!FJsonObjectConverter::JsonValueToUProperty(Convert(F.Value, Ctx), Prop, Prop->ContainerPtrToValuePtr<void>(Target), 0, 0))
			{
				Ctx.Notes.Add(FString::Printf(TEXT("could not set %s.%s"), *What, *F.Key));
			}
		}
	}

	/** References to other UIW widget classes (nested widgets, list entry classes, parent) found anywhere in the value. */
	static void CollectWidgetRefs(const TSharedPtr<FJsonValue>& V, const FString& Self, TSet<FString>& Out)
	{
		if (!V.IsValid())
		{
			return;
		}
		if (V->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& E : V->AsArray())
			{
				CollectWidgetRefs(E, Self, Out);
			}
		}
		else if (V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FString Path, Name;
			if (O->TryGetStringField(TEXT("ObjectPath"), Path) && O->TryGetStringField(TEXT("ObjectName"), Name))
			{
				const FString Pkg = RefPackage(Path);
				if (IsWidgetPackage(Pkg) && Pkg != Self && Name.StartsWith(TEXT("WidgetBlueprintGeneratedClass'")))
				{
					Out.Add(Pkg);
				}
				return;
			}
			FString Soft;
			if (O->TryGetStringField(TEXT("AssetPathName"), Soft))
			{
				return;  // soft class refs (e.g. EndingCreditClass) are not imported as dependencies
			}
			for (const TPair<FString, TSharedPtr<FJsonValue>>& F : O->Values)
			{
				CollectWidgetRefs(F.Value, Self, Out);
			}
		}
	}

	/** Non-widget asset packages referenced anywhere in the value. */
	static void CollectAssetRefs(const TSharedPtr<FJsonValue>& V, const FString& Self, TSet<FString>& Out)
	{
		if (!V.IsValid())
		{
			return;
		}
		if (V->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& E : V->AsArray())
			{
				CollectAssetRefs(E, Self, Out);
			}
		}
		else if (V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			FString Path, Name;
			if (O->TryGetStringField(TEXT("ObjectPath"), Path) && O->TryGetStringField(TEXT("ObjectName"), Name))
			{
				const FString Pkg = RefPackage(Path);
				if (!Pkg.IsEmpty() && Pkg != Self && !IsWidgetPackage(Pkg))
				{
					Out.Add(Pkg);
				}
				return;
			}
			for (const TPair<FString, TSharedPtr<FJsonValue>>& F : O->Values)
			{
				CollectAssetRefs(F.Value, Self, Out);
			}
		}
	}

	static UClass* MappedClass(const FString& Type)
	{
		static const TMap<FString, FString> Map = {
			{ TEXT("LListView"), TEXT("ListView") },
			{ TEXT("LTileView"), TEXT("TileView") },
			{ TEXT("LButton"), TEXT("Button") },
			{ TEXT("LTextBlock"), TEXT("TextBlock") },
			{ TEXT("UIBP_LRichKeyTextBlock_C"), TEXT("RichTextBlock") },
			{ TEXT("UIBP_ButtonWithTooltip_C"), TEXT("Button") },
		};
		const FString* M = Map.Find(Type);
		UClass* C = FindFirstObject<UClass>(M ? **M : *Type, EFindFirstObjectOptions::ExactClass);
		return C && C->IsChildOf(UWidget::StaticClass()) && !C->HasAnyClassFlags(CLASS_Abstract) ? C : nullptr;
	}

	/** 위젯 트리의 ListView/TileView 항목 위젯 블루프린트에 User Object List Entry 인터페이스가 없으면 추가하고 다시 컴파일·저장한다 */
	static void EnsureListEntryInterfaces(UWidgetBlueprint* BP, FContext& Ctx)
	{
		if (!BP || !BP->WidgetTree)
		{
			return;
		}
		TSet<UBlueprint*> Done;
		BP->WidgetTree->ForEachWidget([&](UWidget* W)
		{
			const UListViewBase* List = Cast<UListViewBase>(W);
			UClass* EntryClass = List ? List->GetEntryWidgetClass().Get() : nullptr;
			UBlueprint* EntryBP = EntryClass ? UBlueprint::GetBlueprintFromClass(EntryClass) : nullptr;
			if (!EntryBP || Done.Contains(EntryBP) || EntryClass->ImplementsInterface(UUserObjectListEntry::StaticClass()))
			{
				return;
			}
			Done.Add(EntryBP);
			if (FBlueprintEditorUtils::ImplementNewInterface(EntryBP, UUserObjectListEntry::StaticClass()->GetClassPathName()))
			{
				FKismetEditorUtilities::CompileBlueprint(EntryBP);
				EntryBP->MarkPackageDirty();
				UEditorLoadingAndSavingUtils::SavePackages({ EntryBP->GetPackage() }, false);
				Ctx.Notes.Add(FString::Printf(TEXT("list entry interface added: %s (for %s)"), *EntryBP->GetName(), *W->GetName()));
			}
			else
			{
				Ctx.Notes.Add(FString::Printf(TEXT("list entry interface FAILED: %s (for %s)"), *EntryBP->GetName(), *W->GetName()));
			}
		});
	}

	static ERichCurveExtrapolation Extrap(const TSharedPtr<FJsonObject>& C, const TCHAR* Field)
	{
		const FString S = Str(C, Field);
		const int64 V = S.IsEmpty() ? INDEX_NONE : StaticEnum<ERichCurveExtrapolation>()->GetValueByNameString(S);
		return V == INDEX_NONE ? RCCE_Constant : (ERichCurveExtrapolation)V;
	}

	static TArray<FFrameNumber> Times(const TSharedPtr<FJsonObject>& C)
	{
		TArray<FFrameNumber> T;
		const TArray<TSharedPtr<FJsonValue>>* A = nullptr;
		if (C->TryGetArrayField(TEXT("Times"), A))
		{
			for (const TSharedPtr<FJsonValue>& V : *A)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				T.Add(FFrameNumber(O.IsValid() ? (int32)O->GetNumberField(TEXT("Value")) : (int32)V->AsNumber()));
			}
		}
		return T;
	}

	template <typename TValue>
	static void ReadCurveKey(const TSharedPtr<FJsonObject>& K, TValue& Out)
	{
		Out.Value = K->GetNumberField(TEXT("Value"));
		Out.InterpMode = (ERichCurveInterpMode)(int32)K->GetNumberField(TEXT("InterpMode"));
		Out.TangentMode = (ERichCurveTangentMode)(int32)K->GetNumberField(TEXT("TangentMode"));
		const TSharedPtr<FJsonObject>* T = nullptr;
		if (K->TryGetObjectField(TEXT("Tangent"), T))
		{
			Out.Tangent.ArriveTangent = (*T)->GetNumberField(TEXT("ArriveTangent"));
			Out.Tangent.LeaveTangent = (*T)->GetNumberField(TEXT("LeaveTangent"));
			Out.Tangent.ArriveTangentWeight = (*T)->GetNumberField(TEXT("ArriveTangentWeight"));
			Out.Tangent.LeaveTangentWeight = (*T)->GetNumberField(TEXT("LeaveTangentWeight"));
			Out.Tangent.TangentWeightMode = (ERichCurveTangentWeightMode)(int32)(*T)->GetNumberField(TEXT("TangentWeightMode"));
		}
	}

	/** Fills one channel struct (float / double / byte / bool / integer) from the FModel curve JSON. Returns false for other structs. */
	static bool FillChannel(UScriptStruct* Struct, void* Ptr, const TSharedPtr<FJsonObject>& C, FContext& Ctx)
	{
		const TArray<FFrameNumber> T = Times(C);
		const TArray<TSharedPtr<FJsonValue>>* Vals = nullptr;
		C->TryGetArrayField(TEXT("Values"), Vals);
		const int32 N = Vals ? FMath::Min(T.Num(), Vals->Num()) : 0;
		bool bHasDefault = false;
		C->TryGetBoolField(TEXT("bHasDefaultValue"), bHasDefault);

		if (Struct == FMovieSceneFloatChannel::StaticStruct())
		{
			FMovieSceneFloatChannel* Ch = static_cast<FMovieSceneFloatChannel*>(Ptr);
			for (int32 i = 0; i < N; ++i)
			{
				FMovieSceneFloatValue V;
				ReadCurveKey((*Vals)[i]->AsObject(), V);
				Ch->GetData().AddKey(T[i], V);
			}
			Ch->PreInfinityExtrap = Extrap(C, TEXT("PreInfinityExtrap"));
			Ch->PostInfinityExtrap = Extrap(C, TEXT("PostInfinityExtrap"));
			if (bHasDefault)
			{
				Ch->SetDefault(C->GetNumberField(TEXT("DefaultValue")));
			}
			return true;
		}
		if (Struct == FMovieSceneDoubleChannel::StaticStruct())
		{
			FMovieSceneDoubleChannel* Ch = static_cast<FMovieSceneDoubleChannel*>(Ptr);
			for (int32 i = 0; i < N; ++i)
			{
				FMovieSceneDoubleValue V;
				ReadCurveKey((*Vals)[i]->AsObject(), V);
				Ch->GetData().AddKey(T[i], V);
			}
			Ch->PreInfinityExtrap = Extrap(C, TEXT("PreInfinityExtrap"));
			Ch->PostInfinityExtrap = Extrap(C, TEXT("PostInfinityExtrap"));
			if (bHasDefault)
			{
				Ch->SetDefault(C->GetNumberField(TEXT("DefaultValue")));
			}
			return true;
		}
		if (Struct == FMovieSceneByteChannel::StaticStruct())
		{
			FMovieSceneByteChannel* Ch = static_cast<FMovieSceneByteChannel*>(Ptr);
			for (int32 i = 0; i < N; ++i)
			{
				Ch->GetData().AddKey(T[i], (uint8)(*Vals)[i]->AsNumber());
			}
			const TSharedPtr<FJsonObject>* E = nullptr;
			if (C->TryGetObjectField(TEXT("Enum"), E))
			{
				FString Cls, Leaf;
				SplitRefName(Str(*E, TEXT("ObjectName")), Cls, Leaf);
				if (UEnum* En = FindFirstObject<UEnum>(*Leaf, EFindFirstObjectOptions::ExactClass))
				{
					Ch->SetEnum(En);
				}
			}
			if (bHasDefault)
			{
				Ch->SetDefault((uint8)C->GetNumberField(TEXT("DefaultValue")));
			}
			return true;
		}
		if (Struct == FMovieSceneBoolChannel::StaticStruct())
		{
			FMovieSceneBoolChannel* Ch = static_cast<FMovieSceneBoolChannel*>(Ptr);
			for (int32 i = 0; i < N; ++i)
			{
				Ch->GetData().AddKey(T[i], (*Vals)[i]->AsBool());
			}
			if (bHasDefault)
			{
				Ch->SetDefault(C->GetBoolField(TEXT("DefaultValue")));
			}
			return true;
		}
		if (Struct == FMovieSceneIntegerChannel::StaticStruct())
		{
			FMovieSceneIntegerChannel* Ch = static_cast<FMovieSceneIntegerChannel*>(Ptr);
			for (int32 i = 0; i < N; ++i)
			{
				Ch->GetData().AddKey(T[i], (int32)(*Vals)[i]->AsNumber());
			}
			if (bHasDefault)
			{
				Ch->SetDefault((int32)C->GetNumberField(TEXT("DefaultValue")));
			}
			return true;
		}
		return false;
	}

	/** {"LowerBound":{"Type":1,"Value":{"Value":0}},"UpperBound":{...}} ; Type 0 exclusive, 1 inclusive, 2 open */
	static TRange<FFrameNumber> ReadRange(const TSharedPtr<FJsonObject>& R)
	{
		auto Bound = [](const TSharedPtr<FJsonObject>& B) -> TRangeBound<FFrameNumber>
		{
			if (!B.IsValid())
			{
				return TRangeBound<FFrameNumber>::Open();
			}
			int32 Type = 2;
			const TSharedPtr<FJsonValue> TV = B->TryGetField(TEXT("Type"));
			if (TV.IsValid())
			{
				if (TV->Type == EJson::Number)
				{
					Type = (int32)TV->AsNumber();
				}
				else
				{
					const FString S = TV->AsString();
					Type = S.Contains(TEXT("Exclusive")) ? 0 : S.Contains(TEXT("Inclusive")) ? 1 : 2;
				}
			}
			int32 Value = 0;
			const TSharedPtr<FJsonObject>* VO = nullptr;
			if (B->TryGetObjectField(TEXT("Value"), VO))
			{
				Value = (int32)(*VO)->GetNumberField(TEXT("Value"));
			}
			if (Type == 0)
			{
				return TRangeBound<FFrameNumber>::Exclusive(FFrameNumber(Value));
			}
			if (Type == 1)
			{
				return TRangeBound<FFrameNumber>::Inclusive(FFrameNumber(Value));
			}
			return TRangeBound<FFrameNumber>::Open();
		};
		const TSharedPtr<FJsonObject>* L = nullptr;
		const TSharedPtr<FJsonObject>* U = nullptr;
		R->TryGetObjectField(TEXT("LowerBound"), L);
		R->TryGetObjectField(TEXT("UpperBound"), U);
		return TRange<FFrameNumber>(Bound(L ? *L : nullptr), Bound(U ? *U : nullptr));
	}

	class FImporter
	{
	public:
		bool bReplace = false;
		TSet<FString> Requested;
		TSet<FString> Done;
		TSet<FString> InProgress;
		TArray<FString> Lines;
		int32 Built = 0;

		TMap<FString, TSharedPtr<FExports>> JsonCache;

		/** Partial import: package -> names of the widgets that are kept (kept widgets, their ancestors and descendants). */
		TMap<FString, TSet<FString>> Filters;

		static bool IsTreeWidget(const TSharedPtr<FJsonObject>& O)
		{
			const TSharedPtr<FJsonObject>* Outer = nullptr;
			return O.IsValid() && O->TryGetObjectField(TEXT("Outer"), Outer) && Str(*Outer, TEXT("ObjectName")).StartsWith(TEXT("WidgetTree'"))
				&& !Str(O, TEXT("Type")).EndsWith(TEXT("Slot"));
		}

		/** Kept set for a partial import: KeepNames + every ancestor (through Slot -> Parent) + every descendant. */
		static TSet<FString> ComputeFilter(const FExports& Ex, const TArray<FString>& KeepNames)
		{
			TMap<FString, FString> ParentOf;
			for (const TSharedPtr<FJsonValue>& V : Ex)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				if (!IsTreeWidget(O))
				{
					continue;
				}
				const TSharedPtr<FJsonObject> Slot = At(Ex, Props(O)->TryGetField(TEXT("Slot")));
				const TSharedPtr<FJsonObject> Parent = Slot.IsValid() ? At(Ex, Props(Slot)->TryGetField(TEXT("Parent"))) : nullptr;
				ParentOf.Add(Str(O, TEXT("Name")), Parent.IsValid() ? Str(Parent, TEXT("Name")) : FString());
			}
			const TSet<FString> Keep(KeepNames);
			TSet<FString> Out;
			for (const TPair<FString, FString>& It : ParentOf)
			{
				// descendant (or the kept widget itself): some ancestor-or-self is kept
				bool bUnderKeep = false;
				for (FString N = It.Key; !N.IsEmpty(); N = ParentOf.FindRef(N))
				{
					if (Keep.Contains(N))
					{
						bUnderKeep = true;
						break;
					}
				}
				if (bUnderKeep)
				{
					// it and all its ancestors
					for (FString N = It.Key; !N.IsEmpty(); N = ParentOf.FindRef(N))
					{
						Out.Add(N);
					}
				}
			}
			return Out;
		}

		bool Allowed(const FString& Pkg, const FString& WidgetName) const
		{
			const TSet<FString>* F = Filters.Find(Pkg);
			return !F || F->Contains(WidgetName);
		}

		/* Returned pointer stays valid while the importer lives: the cache holds each export array on the heap
		   (a TMap of values reallocates when dependencies are loaded during recursion - 2026-12-08 crash). */
		const FExports* Load(const FString& GamePath)
		{
			if (TSharedPtr<FExports>* E = JsonCache.Find(GamePath))
			{
				return E->Get();
			}
			FString Text;
			TSharedPtr<FExports> Ex = MakeShared<FExports>();
			if (!FFileHelper::LoadFileToString(Text, *JsonFile(GamePath)) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), *Ex))
			{
				return nullptr;
			}
			JsonCache.Add(GamePath, Ex);
			return Ex.Get();
		}

		static TSharedPtr<FJsonObject> At(const FExports& Ex, const TSharedPtr<FJsonValue>& Ref)
		{
			const TSharedPtr<FJsonObject> R = Obj(Ref);
			int32 Index = -1;
			if (!R.IsValid())
			{
				return nullptr;
			}
			RefPackage(Str(R, TEXT("ObjectPath")), &Index);
			return Ex.IsValidIndex(Index) ? Obj(Ex[Index]) : nullptr;
		}

		static TSharedPtr<FJsonObject> FindType(const FExports& Ex, const TCHAR* Type)
		{
			for (const TSharedPtr<FJsonValue>& V : Ex)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				if (Str(O, TEXT("Type")) == Type)
				{
					return O;
				}
			}
			return nullptr;
		}

		UClass* WidgetClassOf(const FString& Pkg)
		{
			return LoadObject<UClass>(nullptr, *(Pkg + TEXT(".") + FPackageName::GetShortName(Pkg) + TEXT("_C")));
		}

		void Ensure(const FString& GamePath)
		{
			if (Done.Contains(GamePath) || InProgress.Contains(GamePath))
			{
				return;
			}
			const FString Name = FPackageName::GetShortName(GamePath);
			UWidgetBlueprint* Existing = LoadObject<UWidgetBlueprint>(nullptr, *(GamePath + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (Existing && !(bReplace && Requested.Contains(GamePath)))
			{
				Done.Add(GamePath);
				if (Requested.Contains(GamePath))
				{
					Lines.Add(TEXT("EXISTS ") + GamePath);
				}
				return;
			}
			const FExports* Ex = Load(GamePath);
			if (!Ex)
			{
				Lines.Add(TEXT("NOJSON ") + GamePath);
				Done.Add(GamePath);
				return;
			}
			InProgress.Add(GamePath);

			// dependencies first: parent class, nested widget classes, entry classes
			const TSharedPtr<FJsonObject> ClassExport = FindType(*Ex, TEXT("WidgetBlueprintGeneratedClass"));
			FString ParentPkg;
			if (ClassExport.IsValid())
			{
				const TSharedPtr<FJsonObject>* Super = nullptr;
				if (ClassExport->TryGetObjectField(TEXT("SuperStruct"), Super))
				{
					ParentPkg = RefPackage(Str(*Super, TEXT("ObjectPath")));
				}
			}
			TSet<FString> Deps;
			if (IsWidgetPackage(ParentPkg))
			{
				Deps.Add(ParentPkg);
			}
			for (const TSharedPtr<FJsonValue>& V : *Ex)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				if (Filters.Contains(GamePath) && (!IsTreeWidget(O) || !Allowed(GamePath, Str(O, TEXT("Name")))))
				{
					continue;  // partial import: only the kept widgets bring dependencies
				}
				const FString P = WidgetClassPackage(Str(O, TEXT("Class")));
				if (IsWidgetPackage(P) && P != GamePath)
				{
					Deps.Add(P);
				}
				if (O.IsValid() && !Str(O, TEXT("Name")).StartsWith(TEXT("Default__")))
				{
					CollectWidgetRefs(O->TryGetField(TEXT("Properties")), GamePath, Deps);
				}
			}
			for (const FString& D : Deps)
			{
				Ensure(D);
			}

			Build(GamePath, Name, *Ex, ClassExport, ParentPkg, Existing);
			InProgress.Remove(GamePath);
			Done.Add(GamePath);
		}

		UWidget* BuildWidget(UWidgetBlueprint* BP, const FExports& Ex, const TSharedPtr<FJsonObject>& E, FContext& Ctx, int32& Count)
		{
			const FString Type = Str(E, TEXT("Type"));
			const FString Name = Str(E, TEXT("Name"));
			const TSharedPtr<FJsonObject> P = Props(E);
			const TArray<TSharedPtr<FJsonValue>>* Slots = nullptr;
			const bool bHasSlots = P->TryGetArrayField(TEXT("Slots"), Slots) && Slots->Num() > 0;

			UClass* Cls = nullptr;
			const FString ClassPkg = WidgetClassPackage(Str(E, TEXT("Class")));
			if (!ClassPkg.IsEmpty())
			{
				Cls = WidgetClassOf(ClassPkg);
				if (!Cls)
				{
					Ctx.Notes.Add(TEXT("widget class not built: ") + ClassPkg);
				}
			}
			else
			{
				Cls = MappedClass(Type);
				if (Cls && Cls->GetName() != Type)
				{
					Ctx.Notes.Add(FString::Printf(TEXT("class %s -> %s"), *Type, *Cls->GetName()));
				}
			}
			if (!Cls)
			{
				Cls = bHasSlots ? FindFirstObject<UClass>(TEXT("Overlay"), EFindFirstObjectOptions::ExactClass)
				                : FindFirstObject<UClass>(TEXT("Spacer"), EFindFirstObjectOptions::ExactClass);
				Ctx.Notes.Add(FString::Printf(TEXT("unknown class %s (%s) -> %s"), *Type, *Name, *Cls->GetName()));
			}

			UWidget* W = BP->WidgetTree->ConstructWidget<UWidget>(Cls, FName(*Name));
			++Count;
			if (UButton* Btn = Cast<UButton>(W); Btn && Type != TEXT("Button"))
			{
				// original button class (UIBP_ButtonWithTooltip_C, LButton) mapped to the engine Button: its class default
				// style is unknown, the engine default draws a grey box -> states the JSON does not set are not drawn
				FButtonStyle Style = Btn->GetStyle();
				Style.Normal.DrawAs = ESlateBrushDrawType::NoDrawType;
				Style.Hovered.DrawAs = ESlateBrushDrawType::NoDrawType;
				Style.Pressed.DrawAs = ESlateBrushDrawType::NoDrawType;
				Style.Disabled.DrawAs = ESlateBrushDrawType::NoDrawType;
				Btn->SetStyle(Style);
			}
			static const TSet<FString> WidgetSkip = { TEXT("Slot"), TEXT("Slots") };
			Apply(W, P, WidgetSkip, Ctx, Name);

			if (bHasSlots)
			{
				UPanelWidget* Panel = Cast<UPanelWidget>(W);
				for (const TSharedPtr<FJsonValue>& SRef : *Slots)
				{
					const TSharedPtr<FJsonObject> S = At(Ex, SRef);
					if (!S.IsValid())
					{
						continue;
					}
					const TSharedPtr<FJsonObject> SP = Props(S);
					const TSharedPtr<FJsonObject> ChildE = At(Ex, SP->TryGetField(TEXT("Content")));
					if (!ChildE.IsValid())
					{
						Ctx.Notes.Add(TEXT("empty slot in ") + Name);
						continue;
					}
					if (!Allowed(Ctx.CurrentPkg, Str(ChildE, TEXT("Name"))))
					{
						continue;  // partial import
					}
					UWidget* Child = BuildWidget(BP, Ex, ChildE, Ctx, Count);
					if (!Panel)
					{
						Ctx.Notes.Add(FString::Printf(TEXT("%s is not a panel, child %s dropped"), *Name, *Child->GetName()));
						continue;
					}
					UPanelSlot* PS = Panel->AddChild(Child);
					if (!PS)
					{
						Ctx.Notes.Add(FString::Printf(TEXT("%s refused child %s"), *Name, *Child->GetName()));
						continue;
					}
					static const TSet<FString> SlotSkip = { TEXT("Parent"), TEXT("Content") };
					Apply(PS, SP, SlotSkip, Ctx, Child->GetName() + TEXT(".Slot"));
				}
			}
			return W;
		}

		/**
		 * 위젯 머티리얼 트랙(브러시 머티리얼의 스칼라·색 파라미터 애니메이션, 예: 디졸브 Dissolve_Control) 복원.
		 * 파라미터 섹션에 파라미터마다 키 하나로 항목을 만든 뒤, 원작 커브(시간·값·탄젠트·보간)를 FillChannel로 통째로 덮어쓴다.
		 */
		void BuildWidgetMaterialTrack(UMovieScene* MS, const FGuid& Guid, const FExports& Ex, const TSharedPtr<FJsonObject>& TE, FContext& Ctx, int32& TrackCount)
		{
			UMovieSceneWidgetMaterialTrack* Track = MS->AddTrack<UMovieSceneWidgetMaterialTrack>(Guid);
			if (!Track)
			{
				Ctx.Notes.Add(TEXT("could not add track MovieSceneWidgetMaterialTrack"));
				return;
			}
			const TSharedPtr<FJsonObject> TP = Props(TE);
			TArray<FName> Path;
			const TArray<TSharedPtr<FJsonValue>>* PathJson = nullptr;
			if (TP->TryGetArrayField(TEXT("BrushPropertyNamePath"), PathJson))
			{
				for (const TSharedPtr<FJsonValue>& V : *PathJson)
				{
					Path.Add(FName(*V->AsString()));
				}
			}
			if (Path.Num() == 0)
			{
				Path.Add(TEXT("Brush"));
			}
			Track->SetBrushPropertyNamePath(Path);
			++TrackCount;

			const TArray<TSharedPtr<FJsonValue>>* Sections = nullptr;
			if (!TP->TryGetArrayField(TEXT("Sections"), Sections))
			{
				return;
			}
			for (const TSharedPtr<FJsonValue>& SRef : *Sections)
			{
				const TSharedPtr<FJsonObject> SE = At(Ex, SRef);
				if (!SE.IsValid())
				{
					continue;
				}
				UMovieSceneParameterSection* Section = Cast<UMovieSceneParameterSection>(Track->CreateNewSection());
				if (!Section)
				{
					continue;
				}
				const TSharedPtr<FJsonObject> SP = Props(SE);
				const TArray<TSharedPtr<FJsonValue>>* Scalars = nullptr;
				if (SP->TryGetArrayField(TEXT("ScalarParameterNamesAndCurves"), Scalars))
				{
					for (const TSharedPtr<FJsonValue>& V : *Scalars)
					{
						const TSharedPtr<FJsonObject> E = Obj(V);
						const TSharedPtr<FJsonObject>* Curve = nullptr;
						if (!E.IsValid() || !E->TryGetObjectField(TEXT("ParameterCurve"), Curve))
						{
							continue;
						}
						const FName Name(*Str(E, TEXT("ParameterName")));
						Section->AddScalarParameterKey(Name, FFrameNumber(0), 0.f);
						for (FScalarParameterNameAndCurve& S : Section->GetScalarParameterNamesAndCurves())
						{
							if (S.ParameterName == Name)
							{
								S.ParameterCurve.Reset();
								FillChannel(FMovieSceneFloatChannel::StaticStruct(), &S.ParameterCurve, *Curve, Ctx);
							}
						}
					}
				}
				const TArray<TSharedPtr<FJsonValue>>* Colors = nullptr;
				if (SP->TryGetArrayField(TEXT("ColorParameterNamesAndCurves"), Colors))
				{
					for (const TSharedPtr<FJsonValue>& V : *Colors)
					{
						const TSharedPtr<FJsonObject> E = Obj(V);
						if (!E.IsValid())
						{
							continue;
						}
						const FName Name(*Str(E, TEXT("ParameterName")));
						Section->AddColorParameterKey(Name, FFrameNumber(0), FLinearColor::White);
						for (FColorParameterNameAndCurves& C : Section->GetColorParameterNamesAndCurves())
						{
							if (C.ParameterName != Name)
							{
								continue;
							}
							const TCHAR* Fields[] = { TEXT("RedCurve"), TEXT("GreenCurve"), TEXT("BlueCurve"), TEXT("AlphaCurve") };
							FMovieSceneFloatChannel* Channels[] = { &C.RedCurve, &C.GreenCurve, &C.BlueCurve, &C.AlphaCurve };
							for (int32 i = 0; i < 4; ++i)
							{
								const TSharedPtr<FJsonObject>* Curve = nullptr;
								if (E->TryGetObjectField(Fields[i], Curve))
								{
									Channels[i]->Reset();
									FillChannel(FMovieSceneFloatChannel::StaticStruct(), Channels[i], *Curve, Ctx);
								}
							}
						}
					}
				}
				const TSharedPtr<FJsonObject>* RangeO = nullptr;
				const TSharedPtr<FJsonObject>* RangeV = nullptr;
				if (SP->TryGetObjectField(TEXT("SectionRange"), RangeO) && (*RangeO)->TryGetObjectField(TEXT("Value"), RangeV))
				{
					Section->SetRange(ReadRange(*RangeV));
				}
				else
				{
					Section->SetRange(TRange<FFrameNumber>::All());
				}
				Track->AddSection(*Section);
			}
		}

		void BuildTrack(UMovieScene* MS, const FGuid& Guid, const FExports& Ex, const TSharedPtr<FJsonObject>& TE, FContext& Ctx, int32& TrackCount)
		{
			const FString Type = Str(TE, TEXT("Type"));
			if (Type == TEXT("MovieSceneWidgetMaterialTrack"))
			{
				BuildWidgetMaterialTrack(MS, Guid, Ex, TE, Ctx, TrackCount);
				return;
			}
			if (Type == TEXT("MovieSceneEventTrack") || Type == TEXT("MovieSceneMaterialParameterCollectionTrack"))
			{
				Ctx.Notes.Add(TEXT("anim track left out: ") + Type);
				return;
			}
			UClass* TrackClass = FindFirstObject<UClass>(*Type, EFindFirstObjectOptions::ExactClass);
			if (!TrackClass || !TrackClass->IsChildOf(UMovieSceneTrack::StaticClass()))
			{
				Ctx.Notes.Add(TEXT("unknown anim track ") + Type);
				return;
			}
			UMovieSceneTrack* Track = MS->AddTrack(TrackClass, Guid);
			if (!Track)
			{
				Ctx.Notes.Add(TEXT("could not add track ") + Type);
				return;
			}
			const TSharedPtr<FJsonObject> TP = Props(TE);
			const TSharedPtr<FJsonObject>* PB = nullptr;
			if (UMovieScenePropertyTrack* PT = Cast<UMovieScenePropertyTrack>(Track))
			{
				if (TP->TryGetObjectField(TEXT("PropertyBinding"), PB))
				{
					PT->SetPropertyNameAndPath(FName(*Str(*PB, TEXT("PropertyName"))), Str(*PB, TEXT("PropertyPath")));
				}
			}
			static const TSet<FString> TrackSkip = { TEXT("PropertyBinding"), TEXT("Sections"), TEXT("EvaluationField"), TEXT("EvaluationFieldGuid"),
				TEXT("Signature"), TEXT("SectionToKey"), TEXT("EvalOptions") };
			Apply(Track, TP, TrackSkip, Ctx, Type);
			++TrackCount;

			const TArray<TSharedPtr<FJsonValue>>* Sections = nullptr;
			if (!TP->TryGetArrayField(TEXT("Sections"), Sections))
			{
				return;
			}
			for (const TSharedPtr<FJsonValue>& SRef : *Sections)
			{
				const TSharedPtr<FJsonObject> SE = At(Ex, SRef);
				if (!SE.IsValid())
				{
					continue;
				}
				UClass* SectionClass = FindFirstObject<UClass>(*Str(SE, TEXT("Type")), EFindFirstObjectOptions::ExactClass);
				if (!SectionClass || !SectionClass->IsChildOf(UMovieSceneSection::StaticClass()))
				{
					Ctx.Notes.Add(TEXT("unknown section ") + Str(SE, TEXT("Type")));
					continue;
				}
				UMovieSceneSection* Section = NewObject<UMovieSceneSection>(Track, SectionClass, NAME_None, RF_Transactional);
				const TSharedPtr<FJsonObject> SP = Props(SE);
				TSharedPtr<FJsonObject> Rest = MakeShared<FJsonObject>();
				for (const TPair<FString, TSharedPtr<FJsonValue>>& F : SP->Values)
				{
					if (F.Key == TEXT("Easing") || F.Key == TEXT("Signature") || F.Key == TEXT("SectionRange"))
					{
						continue;
					}
					FString Base = F.Key;
					int32 Index = 0;
					int32 Br;
					if (Base.FindChar(TEXT('['), Br))
					{
						Index = FCString::Atoi(*Base.Mid(Br + 1));
						Base.LeftInline(Br);
					}
					FStructProperty* SPr = FindFProperty<FStructProperty>(SectionClass, *Base);
					const TSharedPtr<FJsonObject> CurveJson = Obj(F.Value);
					if (SPr && CurveJson.IsValid() && CurveJson->HasField(TEXT("Times")) && Index < SPr->ArrayDim)
					{
						if (FillChannel(SPr->Struct, SPr->ContainerPtrToValuePtr<void>(Section, Index), CurveJson, Ctx))
						{
							continue;
						}
					}
					Rest->SetField(F.Key, F.Value);
				}
				Apply(Section, Rest, {}, Ctx, Str(SE, TEXT("Type")));
				const TSharedPtr<FJsonObject>* RangeO = nullptr;
				const TSharedPtr<FJsonObject>* RangeV = nullptr;
				if (SP->TryGetObjectField(TEXT("SectionRange"), RangeO) && (*RangeO)->TryGetObjectField(TEXT("Value"), RangeV))
				{
					Section->SetRange(ReadRange(*RangeV));
				}
				else
				{
					Section->SetRange(TRange<FFrameNumber>::All());
				}
				Track->AddSection(*Section);
			}
		}

		int32 BuildAnimation(UWidgetBlueprint* BP, const FExports& Ex, const TSharedPtr<FJsonObject>& AE, FContext& Ctx, int32& TrackCount)
		{
			const TSharedPtr<FJsonObject> AP = Props(AE);
			FString Label = Str(AP, TEXT("DisplayLabel"));
			if (Label.IsEmpty())
			{
				Label = Str(AE, TEXT("Name"));
				Label.RemoveFromEnd(TEXT("_INST"));
			}
			const TSharedPtr<FJsonObject> ME = At(Ex, AP->TryGetField(TEXT("MovieScene")));
			if (!ME.IsValid())
			{
				Ctx.Notes.Add(TEXT("animation without movie scene: ") + Label);
				return 0;
			}
			const TSharedPtr<FJsonObject> MP = Props(ME);

			UWidgetAnimation* Anim = NewObject<UWidgetAnimation>(BP, FName(*Label), RF_Transactional);
			Anim->SetDisplayLabel(Label);
			UMovieScene* MS = NewObject<UMovieScene>(Anim, FName(*Label), RF_Transactional);
			Anim->MovieScene = MS;
			BP->Animations.Add(Anim);
			if (!BP->WidgetVariableNameToGuidMap.Contains(FName(*Label)))
			{
				BP->OnVariableAdded(FName(*Label));
			}

			MS->SetTickResolutionDirectly(FFrameRate(60000, 1));
			const TSharedPtr<FJsonObject>* DR = nullptr;
			if (MP->TryGetObjectField(TEXT("DisplayRate"), DR))
			{
				double Den = 1;
				(*DR)->TryGetNumberField(TEXT("Denominator"), Den);
				MS->SetDisplayRate(FFrameRate((int32)(*DR)->GetNumberField(TEXT("Numerator")), FMath::Max(1, (int32)Den)));
			}
			else
			{
				MS->SetDisplayRate(FFrameRate(20, 1));
			}
			const TSharedPtr<FJsonObject>* PR = nullptr;
			const TSharedPtr<FJsonObject>* PRV = nullptr;
			if (MP->TryGetObjectField(TEXT("PlaybackRange"), PR) && (*PR)->TryGetObjectField(TEXT("Value"), PRV))
			{
				const TRange<FFrameNumber> R = ReadRange(*PRV);
				MS->SetPlaybackRange(R);
#if WITH_EDITORONLY_DATA
				const double End = R.HasUpperBound() ? R.GetUpperBoundValue().Value / 60000.0 : 1.0;
				MS->GetEditorData().WorkStart = 0.0;
				MS->GetEditorData().WorkEnd = End;
				MS->GetEditorData().ViewStart = 0.0;
				MS->GetEditorData().ViewEnd = End;
#endif
			}

			// possessables (original guid -> new guid), then parents
			TMap<FString, FGuid> GuidMap;
			TArray<TPair<FString, FString>> Parents;
			const TArray<TSharedPtr<FJsonValue>>* Poss = nullptr;
			if (MP->TryGetArrayField(TEXT("Possessables"), Poss))
			{
				for (const TSharedPtr<FJsonValue>& V : *Poss)
				{
					const TSharedPtr<FJsonObject> PO = Obj(V);
					UClass* PC = UWidget::StaticClass();
					const TSharedPtr<FJsonObject>* CR = nullptr;
					if (PO->TryGetObjectField(TEXT("PossessedObjectClass"), CR))
					{
						FString Cls, Leaf;
						SplitRefName(Str(*CR, TEXT("ObjectName")), Cls, Leaf);
						const FString Pkg = RefPackage(Str(*CR, TEXT("ObjectPath")));
						UClass* Found = Pkg.IsEmpty() ? FindFirstObject<UClass>(*Leaf, EFindFirstObjectOptions::ExactClass)
						                              : LoadObject<UClass>(nullptr, *(Pkg + TEXT(".") + Leaf), nullptr, LOAD_NoWarn | LOAD_Quiet);
						if (!Found)
						{
							Found = MappedClass(Leaf);
						}
						if (Found)
						{
							PC = Found;
						}
					}
					const FGuid New = MS->AddPossessable(Str(PO, TEXT("Name")), PC);
					GuidMap.Add(Str(PO, TEXT("Guid")), New);
					const FString Parent = Str(PO, TEXT("ParentGuid"));
					if (!Parent.IsEmpty() && Parent != TEXT("00000000-00000000-00000000-00000000"))
					{
						Parents.Add({ Str(PO, TEXT("Guid")), Parent });
					}
				}
			}
			for (const TPair<FString, FString>& It : Parents)
			{
				const FGuid* Child = GuidMap.Find(It.Key);
				const FGuid* Parent = GuidMap.Find(It.Value);
				if (Child && Parent)
				{
					if (FMovieScenePossessable* P = MS->FindPossessable(*Child))
					{
						P->SetParent(*Parent, MS);
					}
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* AB = nullptr;
			if (AP->TryGetArrayField(TEXT("AnimationBindings"), AB))
			{
				for (const TSharedPtr<FJsonValue>& V : *AB)
				{
					const TSharedPtr<FJsonObject> BO = Obj(V);
					const FGuid* G = GuidMap.Find(Str(BO, TEXT("AnimationGuid")));
					if (!G)
					{
						continue;
					}
					FWidgetAnimationBinding B;
					B.AnimationGuid = *G;
					B.WidgetName = FName(*Str(BO, TEXT("WidgetName")));
					const FString SlotName = Str(BO, TEXT("SlotWidgetName"));
					B.SlotWidgetName = SlotName.IsEmpty() ? NAME_None : FName(*SlotName);
					bool bRoot = false;
					BO->TryGetBoolField(TEXT("bIsRootWidget"), bRoot);
					B.bIsRootWidget = bRoot;
					Anim->AnimationBindings.Add(B);
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* OB = nullptr;
			if (MP->TryGetArrayField(TEXT("ObjectBindings"), OB))
			{
				for (const TSharedPtr<FJsonValue>& V : *OB)
				{
					const TSharedPtr<FJsonObject> BO = Obj(V);
					const FGuid* G = GuidMap.Find(Str(BO, TEXT("ObjectGuid")));
					if (!G)
					{
						Ctx.Notes.Add(TEXT("anim binding without possessable: ") + Str(BO, TEXT("BindingName")));
						continue;
					}
					const TArray<TSharedPtr<FJsonValue>>* Tracks = nullptr;
					if (BO->TryGetArrayField(TEXT("Tracks"), Tracks))
					{
						for (const TSharedPtr<FJsonValue>& TRef : *Tracks)
						{
							const TSharedPtr<FJsonObject> TE = At(Ex, TRef);
							if (TE.IsValid())
							{
								BuildTrack(MS, *G, Ex, TE, Ctx, TrackCount);
							}
						}
					}
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* Master = nullptr;
			if ((MP->TryGetArrayField(TEXT("MasterTracks"), Master) || MP->TryGetArrayField(TEXT("Tracks"), Master)) && Master->Num())
			{
				Ctx.Notes.Add(FString::Printf(TEXT("anim %s: %d master tracks left out"), *Label, Master->Num()));
			}
			return 1;
		}

		void Build(const FString& GamePath, const FString& Name, const FExports& Ex, const TSharedPtr<FJsonObject>& ClassExport,
			const FString& ParentPkg, UWidgetBlueprint* Existing)
		{
			FContext Ctx;
			Ctx.CurrentPkg = GamePath;

			UClass* Parent = UUserWidget::StaticClass();
			if (IsWidgetPackage(ParentPkg))
			{
				if (UClass* P = WidgetClassOf(ParentPkg))
				{
					Parent = P;
				}
				else
				{
					Ctx.Notes.Add(TEXT("parent widget not built, using UserWidget: ") + ParentPkg);
				}
			}
			else if (!ParentPkg.IsEmpty() || ClassExport.IsValid())
			{
				// original C++ parent (LWidget, LLoadingWidget ...) or UserWidget
			}

			UWidgetBlueprint* BP = Existing;
			TSet<FName> OldNames;
			if (BP)
			{
				BP->Modify();
				TArray<UWidget*> All;
				BP->WidgetTree->GetAllWidgets(All);
				for (UWidget* W : All)
				{
					OldNames.Add(W->GetFName());
					W->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
					W->MarkAsGarbage();
				}
				BP->WidgetTree->RootWidget = nullptr;
				for (UWidgetAnimation* A : BP->Animations)
				{
					if (A)
					{
						OldNames.Add(A->GetFName());
						A->Rename(nullptr, GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional);
						A->MarkAsGarbage();
					}
				}
				BP->Animations.Empty();
				if (BP->ParentClass != Parent)
				{
					BP->ParentClass = Parent;
				}
			}
			else
			{
				UPackage* Pkg = CreatePackage(*GamePath);
				BP = Cast<UWidgetBlueprint>(FKismetEditorUtilities::CreateBlueprint(Parent, Pkg, FName(*Name), BPTYPE_Normal,
					UWidgetBlueprint::StaticClass(), UWidgetBlueprintGeneratedClass::StaticClass()));
				if (!BP)
				{
					Lines.Add(TEXT("FAIL create ") + GamePath);
					return;
				}
				FAssetRegistryModule::AssetCreated(BP);
			}

			// widget tree
			int32 Count = 0;
			TSharedPtr<FJsonObject> TreeE;
			for (const TSharedPtr<FJsonValue>& V : Ex)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				if (Str(O, TEXT("Type")) == TEXT("WidgetTree"))
				{
					const TSharedPtr<FJsonObject>* Outer = nullptr;
					if (O->TryGetObjectField(TEXT("Outer"), Outer) && Str(*Outer, TEXT("ObjectName")).StartsWith(TEXT("WidgetBlueprintGeneratedClass")))
					{
						TreeE = O;
						break;
					}
				}
			}
			if (TreeE.IsValid())
			{
				const TSharedPtr<FJsonObject> RootE = At(Ex, Props(TreeE)->TryGetField(TEXT("RootWidget")));
				if (RootE.IsValid())
				{
					BP->WidgetTree->RootWidget = BuildWidget(BP, Ex, RootE, Ctx, Count);
				}
			}

			// widget variable guids (like the designer does when widgets are added / removed)
			TArray<UWidget*> NewWidgets;
			BP->WidgetTree->GetAllWidgets(NewWidgets);
			TSet<FName> NewNames;
			for (UWidget* W : NewWidgets)
			{
				NewNames.Add(W->GetFName());
				if (!BP->WidgetVariableNameToGuidMap.Contains(W->GetFName()))
				{
					BP->OnVariableAdded(W->GetFName());
				}
			}

			// animations
			int32 Anims = 0;
			int32 Tracks = 0;
			for (const TSharedPtr<FJsonValue>& V : Ex)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				if (Str(O, TEXT("Type")) == TEXT("WidgetAnimation"))
				{
					if (Filters.Contains(GamePath))
					{
						Ctx.Notes.Add(TEXT("partial import: animation left out ") + Str(O, TEXT("Name")));
						continue;
					}
					Anims += BuildAnimation(BP, Ex, O, Ctx, Tracks);
				}
			}
			for (UWidgetAnimation* A : BP->Animations)
			{
				NewNames.Add(A->GetFName());
			}
			for (const FName& Old : OldNames)
			{
				if (!NewNames.Contains(Old))
				{
					BP->OnVariableRemoved(Old);
				}
			}

			// 엔진 ListView/TileView는 항목 위젯이 User Object List Entry 인터페이스를 구현해야 컴파일된다
			// (원작 LListView는 이 조건이 없었다) → 항목 위젯 블루프린트에 인터페이스를 넣는다
			EnsureListEntryInterfaces(BP, Ctx);

			FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(BP);
			FKismetEditorUtilities::CompileBlueprint(BP);

			// class defaults (only those that exist on the new class; original BP variables are reported)
			for (const TSharedPtr<FJsonValue>& V : Ex)
			{
				const TSharedPtr<FJsonObject> O = Obj(V);
				if (Str(O, TEXT("Name")).StartsWith(TEXT("Default__")) && BP->GeneratedClass)
				{
					static const TSet<FString> CdoSkip = { TEXT("UberGraphFrame"), TEXT("bHasScriptImplementedTick"), TEXT("bHasScriptImplementedPaint") };
					UObject* CDO = BP->GeneratedClass->GetDefaultObject();
					CDO->Modify();
					TSet<FString> Before = Ctx.Notes;
					Apply(CDO, Props(O), CdoSkip, Ctx, TEXT("Default"));
					int32 Vars = 0;
					for (auto It = Ctx.Notes.CreateIterator(); It; ++It)
					{
						if (!Before.Contains(*It) && It->StartsWith(TEXT("no property Default.")))
						{
							++Vars;
							It.RemoveCurrent();
						}
					}
					if (Vars)
					{
						Ctx.Notes.Add(FString::Printf(TEXT("%d original BP variable defaults left out"), Vars));
					}
					break;
				}
			}

			BP->MarkPackageDirty();
			UEditorLoadingAndSavingUtils::SavePackages({ BP->GetPackage() }, false);
			++Built;

			const bool bError = BP->Status == BS_Error;
			FString Line = FString::Printf(TEXT("%s %s parent=%s widgets=%d anims=%d tracks=%d"), bError ? TEXT("COMPILE_ERROR") : TEXT("OK"),
				*GamePath, *Parent->GetName(), Count, Anims, Tracks);
			if (Ctx.Missing.Num())
			{
				Line += TEXT("\n    MISSING ") + FString::Join(Ctx.Missing.Array(), TEXT(", "));
			}
			for (const FString& N : Ctx.Notes)
			{
				Line += TEXT("\n    ") + N;
			}
			Lines.Add(Line);
		}
	};
}

int32 UROPWidgetImportLibrary::ImportFModelWidgets(const TArray<FString>& GamePaths, bool bReplaceExisting, FString& OutReport)
{
	ROPWidgetImport::ExistsCache().Reset();
	ROPWidgetImport::FImporter Importer;
	Importer.bReplace = bReplaceExisting;
	for (const FString& P : GamePaths)
	{
		Importer.Requested.Add(P);
	}
	for (const FString& P : GamePaths)
	{
		Importer.Ensure(P);
	}
	OutReport = FString::Join(Importer.Lines, TEXT("\n"));
	return Importer.Built;
}

int32 UROPWidgetImportLibrary::ImportFModelWidgetPart(const FString& GamePath, const TArray<FString>& KeepWidgetNames, bool bReplaceExisting, FString& OutReport)
{
	using namespace ROPWidgetImport;
	ExistsCache().Reset();
	FImporter Importer;
	Importer.bReplace = bReplaceExisting;
	Importer.Requested.Add(GamePath);
	const FExports* Ex = Importer.Load(GamePath);
	if (!Ex)
	{
		OutReport = TEXT("NOJSON ") + GamePath;
		return 0;
	}
	const TSet<FString> Keep = FImporter::ComputeFilter(*Ex, KeepWidgetNames);
	Importer.Filters.Add(GamePath, Keep);
	Importer.Lines.Add(FString::Printf(TEXT("partial %s keep %s -> %d widgets"), *GamePath, *FString::Join(KeepWidgetNames, TEXT(",")), Keep.Num()));
	Importer.Ensure(GamePath);
	OutReport = FString::Join(Importer.Lines, TEXT("\n"));
	return Importer.Built;
}

TArray<FString> UROPWidgetImportLibrary::FindMissingWidgetAssets(const TArray<FString>& GamePaths)
{
	using namespace ROPWidgetImport;
	ExistsCache().Reset();
	FImporter Loader;
	TSet<FString> Seen;
	TArray<FString> Stack = GamePaths;
	TSet<FString> Assets;
	while (Stack.Num())
	{
		const FString P = Stack.Pop();
		if (Seen.Contains(P))
		{
			continue;
		}
		Seen.Add(P);
		const FExports* Ex = Loader.Load(P);
		if (!Ex)
		{
			continue;
		}
		TSet<FString> Deps;
		for (const TSharedPtr<FJsonValue>& V : *Ex)
		{
			const TSharedPtr<FJsonObject> O = Obj(V);
			if (!O.IsValid() || Str(O, TEXT("Name")).StartsWith(TEXT("Default__")))
			{
				continue;
			}
			const FString CP = WidgetClassPackage(Str(O, TEXT("Class")));
			if (IsWidgetPackage(CP) && CP != P)
			{
				Deps.Add(CP);
			}
			CollectWidgetRefs(O->TryGetField(TEXT("Properties")), P, Deps);
			CollectAssetRefs(O->TryGetField(TEXT("Properties")), P, Assets);
		}
		for (const FString& D : Deps)
		{
			Stack.Add(D);
		}
	}
	TArray<FString> Out;
	for (const FString& A : Assets)
	{
		if (!PackageExists(A))
		{
			Out.Add(A);
		}
	}
	Out.Sort();
	return Out;
}

FString UROPWidgetImportLibrary::DescribeWidgetBlueprint(const FString& WidgetBlueprintPath)
{
	FString Path = WidgetBlueprintPath;
	if (!Path.Contains(TEXT(".")))
	{
		Path += TEXT(".") + FPackageName::GetShortName(Path);
	}
	UWidgetBlueprint* BP = LoadObject<UWidgetBlueprint>(nullptr, *Path);
	if (!BP || !BP->WidgetTree)
	{
		return TEXT("no widget blueprint ") + Path;
	}
	TArray<FString> L;
	L.Add(FString::Printf(TEXT("# %s parent=%s status=%d"), *Path, BP->ParentClass ? *BP->ParentClass->GetName() : TEXT("?"), (int32)BP->Status));

	auto Color = [](const FLinearColor& C) { return FString::Printf(TEXT("(%.3f,%.3f,%.3f,%.3f)"), C.R, C.G, C.B, C.A); };
	TFunction<void(UWidget*, int32)> Walk = [&](UWidget* W, int32 Depth)
	{
		const FString Ind = FString::ChrN(Depth * 2, TEXT(' '));
		L.Add(FString::Printf(TEXT("%s- %s [%s]"), *Ind, *W->GetName(), *W->GetClass()->GetName()));
		if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(W->Slot))
		{
			const FAnchorData D = CS->GetLayout();
			L.Add(FString::Printf(TEXT("%s    slot: anchor=(%g,%g)-(%g,%g) off=(%g,%g,%g,%g) align=(%g,%g) auto=%d z=%d"), *Ind,
				D.Anchors.Minimum.X, D.Anchors.Minimum.Y, D.Anchors.Maximum.X, D.Anchors.Maximum.Y,
				D.Offsets.Left, D.Offsets.Top, D.Offsets.Right, D.Offsets.Bottom, D.Alignment.X, D.Alignment.Y,
				CS->GetAutoSize() ? 1 : 0, CS->GetZOrder()));
		}
		else if (W->Slot)
		{
			FString Pad;
			if (FProperty* P = W->Slot->GetClass()->FindPropertyByName(TEXT("Padding")))
			{
				P->ExportTextItem_Direct(Pad, P->ContainerPtrToValuePtr<void>(W->Slot), nullptr, nullptr, PPF_None);
			}
			L.Add(FString::Printf(TEXT("%s    slot: [%s] padding=%s"), *Ind, *W->Slot->GetClass()->GetName(), *Pad));
		}
		L.Add(FString::Printf(TEXT("%s    vis=%s opacity=%g"), *Ind, *StaticEnum<ESlateVisibility>()->GetNameStringByValue((int64)W->GetVisibility()), W->GetRenderOpacity()));
		if (UImage* I = Cast<UImage>(W))
		{
			const FSlateBrush& B = I->GetBrush();
			L.Add(FString::Printf(TEXT("%s    brush res=%s size=(%g,%g) draw=%d tint=%s color=%s"), *Ind,
				B.GetResourceObject() ? *B.GetResourceObject()->GetPathName() : TEXT("none"), B.ImageSize.X, B.ImageSize.Y, (int32)B.DrawAs,
				*Color(B.TintColor.GetSpecifiedColor()), *Color(I->GetColorAndOpacity())));
		}
		if (UTextBlock* T = Cast<UTextBlock>(W))
		{
			const FSlateFontInfo F = T->GetFont();
			L.Add(FString::Printf(TEXT("%s    text=\"%s\" font=%s/%s %g"), *Ind, *T->GetText().ToString(),
				F.FontObject ? *F.FontObject->GetName() : TEXT("none"), *F.TypefaceFontName.ToString(), (float)F.Size));
		}
		if (UPanelWidget* P = Cast<UPanelWidget>(W))
		{
			for (int32 i = 0; i < P->GetChildrenCount(); ++i)
			{
				if (UWidget* C = P->GetChildAt(i))
				{
					Walk(C, Depth + 1);
				}
			}
		}
	};
	if (BP->WidgetTree->RootWidget)
	{
		Walk(BP->WidgetTree->RootWidget, 0);
	}
	for (UWidgetAnimation* A : BP->Animations)
	{
		if (!A || !A->MovieScene)
		{
			continue;
		}
		UMovieScene* MS = A->MovieScene;
		const TRange<FFrameNumber> R = MS->GetPlaybackRange();
		L.Add(FString::Printf(TEXT("anim %s len=%.3fs bindings=%d"), *A->GetName(),
			MS->GetTickResolution().AsSeconds(R.GetUpperBoundValue() - R.GetLowerBoundValue()), A->AnimationBindings.Num()));
		for (const FWidgetAnimationBinding& WB : A->AnimationBindings)
		{
			const FMovieSceneBinding* SB = MS->FindBinding(WB.AnimationGuid);
			if (!SB)
			{
				continue;
			}
			for (UMovieSceneTrack* T : SB->GetTracks())
			{
				const UMovieScenePropertyTrack* PT = Cast<UMovieScenePropertyTrack>(T);
				int32 Keys = 0;
				for (UMovieSceneSection* S : T->GetAllSections())
				{
					for (const FMovieSceneChannelEntry& E : S->GetChannelProxy().GetAllEntries())
					{
						for (FMovieSceneChannel* Ch : E.GetChannels())
						{
							Keys += Ch ? Ch->GetNumKeys() : 0;
						}
					}
				}
				L.Add(FString::Printf(TEXT("    %s : %s %s keys=%d"), *WB.WidgetName.ToString(), *T->GetClass()->GetName(),
					PT ? *PT->GetPropertyPath().ToString() : TEXT(""), Keys));
			}
		}
	}
	return FString::Join(L, TEXT("\n"));
}