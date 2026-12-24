#include "ROPNiagaraEditorLibrary.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "FileHelpers.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NiagaraEmitter.h"
#include "NiagaraExternalSystemEditorUtilities.h"
#include "NiagaraLightRendererProperties.h"
#include "NiagaraMeshRendererProperties.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraScript.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "NiagaraVariant.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "ShaderCompiler.h"
#include "SourceControlHelpers.h"

namespace ROPNiagaraBuilder
{
	static const FString DefaultFxFolder = TEXT("/Game/ArtAsset/FX/03_Monster/1_Boss/Arlecchino");
	static const FString DefaultSystemTemplate = TEXT("/Niagara/DefaultAssets/Templates/Systems/MinimalLightweight.MinimalLightweight");
	static const FString EmitterTemplateDir = TEXT("/Niagara/DefaultAssets/Templates/Emitters/");

	FString FormatContextErrors(const TArray<FText>& Errors)
	{
		TArray<FString> Lines;
		for (const FText& E : Errors)
		{
			Lines.Add(E.ToString());
		}
		return FString::Join(Lines, TEXT("; "));
	}

	FString NormalizeSystemPackage(const FString& InSys)
	{
		FString S = InSys.TrimStartAndEnd();
		int32 DotIdx = INDEX_NONE;
		if (S.FindLastChar(TEXT('.'), DotIdx) && DotIdx > S.Find(TEXT("/"), ESearchCase::IgnoreCase, ESearchDir::FromEnd))
		{
			S = S.Left(DotIdx);
		}
		if (!S.StartsWith(TEXT("/")))
		{
			S = DefaultFxFolder / S;
		}
		return S;
	}

	FString ResolveAssetInternal(const FString& NameOrPath, const FString& ExpectedClass)
	{
		FString Raw = NameOrPath.TrimStartAndEnd();
		if (Raw.IsEmpty())
		{
			return FString();
		}

		// 1. If already a valid path and exists in AssetRegistry or memory, return "/Pkg/Name.Name"
		IAssetRegistry& AR = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		if (Raw.StartsWith(TEXT("/")))
		{
			FString ObjPath = Raw;
			int32 LastSlash = INDEX_NONE;
			int32 LastDot = INDEX_NONE;
			Raw.FindLastChar(TEXT('/'), LastSlash);
			Raw.FindLastChar(TEXT('.'), LastDot);
			if (LastDot == INDEX_NONE || LastDot < LastSlash)
			{
				const FString AssetName = Raw.Mid(LastSlash + 1);
				ObjPath = Raw + TEXT(".") + AssetName;
			}
			FAssetData ExactData = AR.GetAssetByObjectPath(FSoftObjectPath(ObjPath));
			if (ExactData.IsValid() || FindObject<UObject>(nullptr, *ObjPath) != nullptr)
			{
				return ObjPath;
			}
			// Fallback: extract base asset name in case folder was wrong (e.g. Material_Inst vs Material)
			Raw = FPaths::GetBaseFilename(Raw);
		}
		else
		{
			int32 Dot = INDEX_NONE;
			if (Raw.FindChar(TEXT('.'), Dot))
			{
				Raw = Raw.Left(Dot);
			}
		}

		// 2. Search AssetRegistry under /Game by asset name
		FARFilter Filter;
		Filter.PackagePaths.Add(TEXT("/Game"));
		Filter.bRecursivePaths = true;
		TArray<FAssetData> Assets;
		AR.GetAssets(Filter, Assets);

		const FName TargetName(*Raw);
		FAssetData BestMatch;
		for (const FAssetData& AD : Assets)
		{
			if (AD.AssetName != TargetName)
			{
				continue;
			}
			const FString ClsName = AD.AssetClassPath.GetAssetName().ToString();
			if (!ExpectedClass.IsEmpty())
			{
				if (ExpectedClass == TEXT("Material") && !ClsName.Contains(TEXT("Material")))
				{
					continue;
				}
				if (ExpectedClass == TEXT("StaticMesh") && ClsName != TEXT("StaticMesh"))
				{
					continue;
				}
				if (ExpectedClass == TEXT("NiagaraSystem") && ClsName != TEXT("NiagaraSystem"))
				{
					continue;
				}
			}
			BestMatch = AD;
			// Prefer FX resource folders if multiple exist
			if (AD.PackageName.ToString().Contains(TEXT("/FX/")))
			{
				break;
			}
		}

		if (BestMatch.IsValid())
		{
			return BestMatch.GetSoftObjectPath().ToString();
		}
		return FString();
	}

	FNiagaraTypeDefinition InferParameterType(const FString& KeyWithOptionalType, FName& OutCleanName)
	{
		FString NamePart = KeyWithOptionalType;
		FString TypeHint;
		int32 PipeIdx = INDEX_NONE;
		if (KeyWithOptionalType.FindChar(TEXT('|'), PipeIdx))
		{
			NamePart = KeyWithOptionalType.Left(PipeIdx).TrimStartAndEnd();
			TypeHint = KeyWithOptionalType.Mid(PipeIdx + 1).TrimStartAndEnd().ToLower();
		}
		if (!NamePart.Contains(TEXT(".")))
		{
			NamePart = TEXT("Particles.") + NamePart;
		}
		OutCleanName = FName(*NamePart);

		if (!TypeHint.IsEmpty())
		{
			if (TypeHint == TEXT("int") || TypeHint == TEXT("int32")) return FNiagaraTypeDefinition::GetIntDef();
			if (TypeHint == TEXT("bool")) return FNiagaraTypeDefinition::GetBoolDef();
			if (TypeHint == TEXT("vec2") || TypeHint == TEXT("v2") || TypeHint == TEXT("float2")) return FNiagaraTypeDefinition::GetVec2Def();
			if (TypeHint == TEXT("vec3") || TypeHint == TEXT("v3") || TypeHint == TEXT("float3")) return FNiagaraTypeDefinition::GetVec3Def();
			if (TypeHint == TEXT("vec4") || TypeHint == TEXT("v4") || TypeHint == TEXT("float4")) return FNiagaraTypeDefinition::GetVec4Def();
			if (TypeHint == TEXT("quat") || TypeHint == TEXT("q4")) return FNiagaraTypeDefinition::GetQuatDef();
			if (TypeHint == TEXT("color") || TypeHint == TEXT("col")) return FNiagaraTypeDefinition::GetColorDef();
			if (TypeHint == TEXT("pos") || TypeHint == TEXT("position")) return FNiagaraTypeDefinition::GetPositionDef();
			return FNiagaraTypeDefinition::GetFloatDef();
		}

		if (NamePart.EndsWith(TEXT(".Position")))
		{
			return FNiagaraTypeDefinition::GetPositionDef();
		}
		if (NamePart.EndsWith(TEXT(".Color")))
		{
			return FNiagaraTypeDefinition::GetColorDef();
		}
		if (NamePart.EndsWith(TEXT(".MeshOrientation")))
		{
			return FNiagaraTypeDefinition::GetQuatDef();
		}
		if (NamePart.EndsWith(TEXT(".SpriteSize")) || NamePart.EndsWith(TEXT(".UVScale")) || NamePart.EndsWith(TEXT(".PivotOffset")) || NamePart.EndsWith(TEXT(".RibbonV0RangeOverride")))
		{
			return FNiagaraTypeDefinition::GetVec2Def();
		}
		if (NamePart.EndsWith(TEXT(".Velocity")) || NamePart.EndsWith(TEXT(".Scale")) || NamePart.EndsWith(TEXT(".SpriteFacing")) ||
			NamePart.EndsWith(TEXT(".SpriteAlignment")) || NamePart.EndsWith(TEXT(".RibbonFacing")))
		{
			return FNiagaraTypeDefinition::GetVec3Def();
		}
		if (NamePart.EndsWith(TEXT(".DynamicMaterialParameter")) || NamePart.EndsWith(TEXT(".DynamicMaterialParameter1")) ||
			NamePart.EndsWith(TEXT(".DynamicMaterialParameter2")) || NamePart.EndsWith(TEXT(".DynamicMaterialParameter3")))
		{
			return FNiagaraTypeDefinition::GetVec4Def();
		}
		if (NamePart.EndsWith(TEXT(".RibbonIndex")) || NamePart.EndsWith(TEXT(".VisibilityTag")) || NamePart.EndsWith(TEXT(".MeshIndex")))
		{
			return FNiagaraTypeDefinition::GetIntDef();
		}
		return FNiagaraTypeDefinition::GetFloatDef();
	}

	void SetInputHlsl(UNiagaraSystem* System, FName EmitterName, FName ScriptName, FName ModuleName, FName InputName, const FString& Hlsl, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackItemReference Ref(System, EmitterName, ScriptName, ModuleName);
		Ref.InputNameStack.Add(InputName);
		FNiagaraExt_StackInputValue Val;
		Val.InitializeAs<FNiagaraExt_StackInputData_HlslExpression>();
		Val.GetMutable<FNiagaraExt_StackInputData_HlslExpression>().HlslExpression = Hlsl;
		UNiagaraExternalEditUtilities::SetStackInputData(Ref, Val, Context);
	}

	void SetInputFloat(UNiagaraSystem* System, FName EmitterName, FName ScriptName, FName ModuleName, FName InputName, float Value, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackItemReference Ref(System, EmitterName, ScriptName, ModuleName);
		Ref.InputNameStack.Add(InputName);
		FNiagaraExt_StackInputValue Val;
		FNiagaraFloat NF;
		NF.Value = Value;
		Val.InitializeAs<FNiagaraFloat>(NF);
		UNiagaraExternalEditUtilities::SetStackInputData(Ref, Val, Context);
	}

	void SetInputInt(UNiagaraSystem* System, FName EmitterName, FName ScriptName, FName ModuleName, FName InputName, int32 Value, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackItemReference Ref(System, EmitterName, ScriptName, ModuleName);
		Ref.InputNameStack.Add(InputName);
		FNiagaraExt_StackInputValue Val;
		FNiagaraInt32 NI;
		NI.Value = Value;
		Val.InitializeAs<FNiagaraInt32>(NI);
		UNiagaraExternalEditUtilities::SetStackInputData(Ref, Val, Context);
	}

	void SetInputBool(UNiagaraSystem* System, FName EmitterName, FName ScriptName, FName ModuleName, FName InputName, bool bValue, FNiagaraExternalEditContext& Context)
	{
		FNiagaraExt_StackItemReference Ref(System, EmitterName, ScriptName, ModuleName);
		Ref.InputNameStack.Add(InputName);
		FNiagaraExt_StackInputValue Val;
		FNiagaraBool NB;
		NB.SetValue(bValue);
		Val.InitializeAs<FNiagaraBool>(NB);
		UNiagaraExternalEditUtilities::SetStackInputData(Ref, Val, Context);
	}

	void SetInputEnum(UNiagaraSystem* System, FName EmitterName, FName ScriptName, FName ModuleName, FName InputName, const FString& EnumAssetPath, const FString& EnumName, const FString& DisplayName, FNiagaraExternalEditContext& Context)
	{
		UEnum* EnumObj = LoadObject<UEnum>(nullptr, *EnumAssetPath);
		if (!EnumObj)
		{
			Context.Error(FText::FromString(FString::Printf(TEXT("Failed to load enum: %s"), *EnumAssetPath)));
			return;
		}
		FNiagaraExt_StackItemReference Ref(System, EmitterName, ScriptName, ModuleName);
		Ref.InputNameStack.Add(InputName);
		FNiagaraExt_StackInputValue Val;
		Val.InitializeAs<FNiagaraExt_StackInputData_Enum>();
		FNiagaraExt_StackInputData_Enum& E = Val.GetMutable<FNiagaraExt_StackInputData_Enum>();
		E.Enum = EnumObj;
		E.EnumName = FName(*EnumName);
		E.DisplayName = FText::FromString(DisplayName);
		UNiagaraExternalEditUtilities::SetStackInputData(Ref, Val, Context);
	}

	void ApplySetParametersJson(UNiagaraSystem* System, FName EmitterName, FName ScriptName, const TSharedPtr<FJsonObject>& ParamObj, FNiagaraExternalEditContext& Context)
	{
		if (!ParamObj.IsValid() || ParamObj->Values.IsEmpty())
		{
			return;
		}

		TArray<TPair<FName, FString>> OrderedHlsl;
		TArray<FNiagaraExt_SetParameterEntry> Entries;
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : ParamObj->Values)
		{
			FName CleanName;
			FNiagaraTypeDefinition TypeDef = InferParameterType(Pair.Key, CleanName);

			FString Expr;
			if (Pair.Value->Type == EJson::Number)
			{
				Expr = FString::SanitizeFloat(Pair.Value->AsNumber());
				if (!Expr.Contains(TEXT(".")))
				{
					Expr += TEXT(".0");
				}
			}
			else
			{
				Expr = Pair.Value->AsString();
			}

			FNiagaraExt_SetParameterEntry Entry;
			Entry.Variable.Name = CleanName;
			Entry.Variable.Type = TypeDef;
			Entries.Add(Entry);
			OrderedHlsl.Emplace(CleanName, Expr);
		}

		FNiagaraExt_StackItemReference ScriptRef(System, EmitterName, ScriptName);
		FNiagaraExt_ScriptStackTopology ScriptTopo;
		UNiagaraExternalEditUtilities::GetScriptStackTopology(ScriptRef, ScriptTopo, Context);

		FName SetVarsModName = NAME_None;
		TSet<FName> ExistingInputs;
		for (const FNiagaraExt_ModuleTopology& Mod : ScriptTopo.Modules)
		{
			if (Mod.bIsSetParametersModule)
			{
				SetVarsModName = Mod.ModuleName;
				ExistingInputs.Empty();
				for (const FNiagaraExt_StackInputTopology& Inp : Mod.Inputs)
				{
					ExistingInputs.Add(Inp.Name);
				}
			}
		}

		if (SetVarsModName.IsNone())
		{
			FNiagaraExt_ModuleTopology NewModTopo;
			UNiagaraExternalEditUtilities::AddSetParametersModule(ScriptRef, Entries, NewModTopo, Context);
			SetVarsModName = NewModTopo.ModuleName;
		}
		else
		{
			for (const FNiagaraExt_SetParameterEntry& Entry : Entries)
			{
				if (!ExistingInputs.Contains(Entry.Variable.Name))
				{
					FNiagaraExt_StackItemReference ModRef(System, EmitterName, ScriptName, SetVarsModName);
					FNiagaraExt_ModuleTopology UpdatedTopo;
					UNiagaraExternalEditUtilities::AddSetParameterEntry(ModRef, Entry, UpdatedTopo, Context);
					if (!UpdatedTopo.ModuleName.IsNone())
					{
						SetVarsModName = UpdatedTopo.ModuleName;
					}
				}
			}
		}

		if (!SetVarsModName.IsNone())
		{
			for (const TPair<FName, FString>& Item : OrderedHlsl)
			{
				SetInputHlsl(System, EmitterName, ScriptName, SetVarsModName, Item.Key, Item.Value, Context);
			}
		}
	}

	FString SerializeJsonObj(const TSharedPtr<FJsonObject>& Obj)
	{
		FString Out;
		TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
		FJsonSerializer::Serialize(Obj.ToSharedRef(), Writer);
		return Out;
	}

	TSharedPtr<FJsonObject> MakeRefObj(const FString& ResolvedObjPath)
	{
		TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("refPath"), ResolvedObjPath);
		return O;
	}

	bool SaveNiagaraPackageWithSourceControl(UNiagaraSystem* System, FString& OutError)
	{
		if (!System)
		{
			OutError = TEXT("Null system");
			return false;
		}
		UPackage* Pkg = System->GetPackage();
		const FString PkgName = Pkg->GetName();
		const FString DiskPath = FPackageName::LongPackageNameToFilename(PkgName, FPackageName::GetAssetPackageExtension());

		if (FPlatformFileManager::Get().GetPlatformFile().FileExists(*DiskPath))
		{
			USourceControlHelpers::CheckOutOrAddFile(DiskPath, /*bSilent=*/true);
		}
		System->MarkPackageDirty();
		const bool bSaved = UEditorLoadingAndSavingUtils::SavePackages({ Pkg }, /*bOnlyDirty=*/false);
		if (bSaved && FPlatformFileManager::Get().GetPlatformFile().FileExists(*DiskPath))
		{
			USourceControlHelpers::CheckOutOrAddFile(DiskPath, /*bSilent=*/true);
		}
		if (!bSaved)
		{
			OutError = FString::Printf(TEXT("SavePackages failed for %s"), *PkgName);
		}
		return bSaved;
	}

	TSharedPtr<FJsonObject> ProcessOneSystem(const TSharedPtr<FJsonObject>& SysObj)
	{
		const double StartSec = FPlatformTime::Seconds();
		TSharedPtr<FJsonObject> Report = MakeShared<FJsonObject>();

		FString RawSysName;
		if (!SysObj->TryGetStringField(TEXT("system"), RawSysName) || RawSysName.IsEmpty())
		{
			Report->SetBoolField(TEXT("ok"), false);
			Report->SetStringField(TEXT("error"), TEXT("Missing 'system' field"));
			return Report;
		}

		const FString PkgPath = NormalizeSystemPackage(RawSysName);
		const FString AssetName = FPaths::GetBaseFilename(PkgPath);
		const FString FolderPath = FPaths::GetPath(PkgPath);
		const FString FullObjPath = PkgPath + TEXT(".") + AssetName;
		Report->SetStringField(TEXT("system"), PkgPath);

		UNiagaraSystem* System = LoadObject<UNiagaraSystem>(nullptr, *FullObjPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		const bool bWasCreated = (System == nullptr);

		if (bWasCreated)
		{
			UNiagaraSystem* TplSys = LoadObject<UNiagaraSystem>(nullptr, *DefaultSystemTemplate);
			FNiagaraExternalEditContext CreateCtx;
			System = UNiagaraExternalEditUtilities::CreateNiagaraSystem(AssetName, FolderPath, TplSys, CreateCtx);
			if (!System || CreateCtx.HasErrors())
			{
				Report->SetBoolField(TEXT("ok"), false);
				Report->SetStringField(TEXT("error"), TEXT("CreateNiagaraSystem failed: ") + FormatContextErrors(CreateCtx.Errors));
				return Report;
			}
			FAssetRegistryModule::AssetCreated(System);
		}

		bool bRebuild = bWasCreated;
		SysObj->TryGetBoolField(TEXT("rebuild"), bRebuild);

		TArray<FString> RibbonIdJobs; // "EmitterName|AttrName"

		// Single FNiagaraExternalEditContext scope across ALL edits on this system!
		{
			FNiagaraExternalEditContext Ctx(System);

			// 1. User float/color parameters
			FNiagaraExt_UserVariables ExistingUVs;
			UNiagaraExternalEditUtilities::GetUserVariables(System, ExistingUVs, Ctx);
			TSet<FName> HaveUVs;
			for (const FNiagaraExt_UserVariable& UV : ExistingUVs.UserVariables)
			{
				HaveUVs.Add(UV.Name);
			}

			const TSharedPtr<FJsonObject>* UserObj = nullptr;
			if (SysObj->TryGetObjectField(TEXT("user"), UserObj) && UserObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*UserObj)->Values)
				{
					const FString Bare = Pair.Key.StartsWith(TEXT("User.")) ? Pair.Key.Mid(5) : Pair.Key;
					const FName FullUser(*FString(TEXT("User.") + Bare));
					const float FVal = static_cast<float>(Pair.Value->AsNumber());

					if (!HaveUVs.Contains(FullUser) && !HaveUVs.Contains(FName(*Bare)))
					{
						FNiagaraExt_UserVariable NewUV;
						NewUV.Name = FullUser;
						NewUV.Type = FNiagaraTypeDefinition::GetFloatDef();
						FNiagaraVariant Variant;
						Variant.SetBytes(reinterpret_cast<const uint8*>(&FVal), sizeof(float));
						NewUV.DefaultValue.Set(NewUV.Type, Variant);
						UNiagaraExternalEditUtilities::AddUserVariable(System, NewUV, Ctx);
						HaveUVs.Add(FullUser);
					}
					const FNiagaraVariable StoreVar(FNiagaraTypeDefinition::GetFloatDef(), FullUser);
					if (System->GetExposedParameters().IndexOf(StoreVar) != INDEX_NONE)
					{
						System->GetExposedParameters().SetParameterValue(FVal, StoreVar, false);
					}
				}
			}

			const TSharedPtr<FJsonObject>* UserColObj = nullptr;
			if (SysObj->TryGetObjectField(TEXT("user_colors"), UserColObj) && UserColObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*UserColObj)->Values)
				{
					const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
					if (!Pair.Value->TryGetArray(Arr) || Arr->Num() < 3)
					{
						continue;
					}
					const FLinearColor Col(
						static_cast<float>((*Arr)[0]->AsNumber()),
						static_cast<float>((*Arr)[1]->AsNumber()),
						static_cast<float>((*Arr)[2]->AsNumber()),
						Arr->Num() >= 4 ? static_cast<float>((*Arr)[3]->AsNumber()) : 1.0f);

					const FString Bare = Pair.Key.StartsWith(TEXT("User.")) ? Pair.Key.Mid(5) : Pair.Key;
					const FName FullUser(*FString(TEXT("User.") + Bare));
					if (!HaveUVs.Contains(FullUser) && !HaveUVs.Contains(FName(*Bare)))
					{
						FNiagaraExt_UserVariable NewUV;
						NewUV.Name = FullUser;
						NewUV.Type = FNiagaraTypeDefinition::GetColorDef();
						FNiagaraVariant Variant;
						Variant.SetBytes(reinterpret_cast<const uint8*>(&Col), sizeof(FLinearColor));
						NewUV.DefaultValue.Set(NewUV.Type, Variant);
						UNiagaraExternalEditUtilities::AddUserVariable(System, NewUV, Ctx);
						HaveUVs.Add(FullUser);
					}
					const FNiagaraVariable StoreVar(FNiagaraTypeDefinition::GetColorDef(), FullUser);
					if (System->GetExposedParameters().IndexOf(StoreVar) != INDEX_NONE)
					{
						System->GetExposedParameters().SetParameterValue(Col, StoreVar, false);
					}
				}
			}

			// User Vector3 parameters ("user_vectors": { "Name": [x, y, z] })
			const TSharedPtr<FJsonObject>* UserVecObj = nullptr;
			if (SysObj->TryGetObjectField(TEXT("user_vectors"), UserVecObj) && UserVecObj->IsValid())
			{
				for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : (*UserVecObj)->Values)
				{
					const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
					if (!Pair.Value->TryGetArray(Arr) || Arr->Num() < 3)
					{
						continue;
					}
					const FVector3f Vec(
						static_cast<float>((*Arr)[0]->AsNumber()),
						static_cast<float>((*Arr)[1]->AsNumber()),
						static_cast<float>((*Arr)[2]->AsNumber()));

					const FString Bare = Pair.Key.StartsWith(TEXT("User.")) ? Pair.Key.Mid(5) : Pair.Key;
					const FName FullUser(*FString(TEXT("User.") + Bare));
					if (!HaveUVs.Contains(FullUser) && !HaveUVs.Contains(FName(*Bare)))
					{
						FNiagaraExt_UserVariable NewUV;
						NewUV.Name = FullUser;
						NewUV.Type = FNiagaraTypeDefinition::GetVec3Def();
						FNiagaraVariant Variant;
						Variant.SetBytes(reinterpret_cast<const uint8*>(&Vec), sizeof(FVector3f));
						NewUV.DefaultValue.Set(NewUV.Type, Variant);
						UNiagaraExternalEditUtilities::AddUserVariable(System, NewUV, Ctx);
						HaveUVs.Add(FullUser);
					}
					const FNiagaraVariable StoreVar(FNiagaraTypeDefinition::GetVec3Def(), FullUser);
					if (System->GetExposedParameters().IndexOf(StoreVar) != INDEX_NONE)
					{
						System->GetExposedParameters().SetParameterValue(Vec, StoreVar, false);
					}
				}
			}

			// 2. Existing emitters & rebuild / remove_emitters handling
			FNiagaraExt_SystemSummary Summary;
			UNiagaraExternalEditUtilities::GetSystemSummary(System, Summary, Ctx);
			TSet<FName> ExistingEmitters;
			for (const FNiagaraExt_EmitterSummary& ES : Summary.Emitters)
			{
				ExistingEmitters.Add(ES.EmitterName);
			}

			if (bRebuild)
			{
				for (const FName& EmToRemove : ExistingEmitters)
				{
					UNiagaraExternalEditUtilities::RemoveEmitter(FNiagaraExt_StackItemReference(System, EmToRemove), Ctx);
				}
				ExistingEmitters.Empty();
			}
			else
			{
				const TArray<TSharedPtr<FJsonValue>>* RmEmitters = nullptr;
				if (SysObj->TryGetArrayField(TEXT("remove_emitters"), RmEmitters))
				{
					for (const TSharedPtr<FJsonValue>& V : *RmEmitters)
					{
						const FName RmName(*V->AsString());
						if (ExistingEmitters.Contains(RmName))
						{
							UNiagaraExternalEditUtilities::RemoveEmitter(FNiagaraExt_StackItemReference(System, RmName), Ctx);
							ExistingEmitters.Remove(RmName);
						}
					}
				}
			}

			// 3. Process each emitter spec
			const TArray<TSharedPtr<FJsonValue>>* EmittersArr = nullptr;
			int32 ProcessedEmitters = 0;
			bool bAnyInfiniteEmitter = false;
			if (SysObj->TryGetArrayField(TEXT("emitters"), EmittersArr))
			{
				for (const TSharedPtr<FJsonValue>& EmVal : *EmittersArr)
				{
					const TSharedPtr<FJsonObject> EmObj = EmVal->AsObject();
					if (!EmObj.IsValid())
					{
						continue;
					}
					FString EmNameStr;
					if (!EmObj->TryGetStringField(TEXT("name"), EmNameStr) || EmNameStr.IsEmpty())
					{
						continue;
					}
					const FName EmName(*EmNameStr);
					const bool bHasCount = EmObj->HasField(TEXT("count"));
					const bool bHasRate = EmObj->HasField(TEXT("rate"));
					if (bHasRate)
					{
						bAnyInfiniteEmitter = true;
					}
					const bool bIsNewEmitter = !ExistingEmitters.Contains(EmName);

					if (bIsNewEmitter)
					{
						FString TplName = bHasCount ? TEXT("OmnidirectionalBurst") : TEXT("Fountain");
						EmObj->TryGetStringField(TEXT("tpl"), TplName);
						const FString TplPath = TplName.StartsWith(TEXT("/")) ? TplName : (EmitterTemplateDir + TplName + TEXT(".") + TplName);
						UNiagaraEmitter* TplEmitter = LoadObject<UNiagaraEmitter>(nullptr, *TplPath);
						if (!TplEmitter)
						{
							Ctx.Error(FText::FromString(FString::Printf(TEXT("Failed to load template emitter: %s"), *TplPath)));
							continue;
						}
						FNiagaraExt_EmitterTopology AddedTopo;
						UNiagaraExternalEditUtilities::AddEmitter(TplEmitter, EmName, AddedTopo, Ctx);
						ExistingEmitters.Add(EmName);
					}

					// LocalSpace / InterpolatedSpawning
					bool bLocal = false;
					if (EmObj->TryGetBoolField(TEXT("local"), bLocal))
					{
						bool bInterp = true;
						EmObj->TryGetBoolField(TEXT("interp"), bInterp);
						TSharedPtr<FJsonObject> EDataObj = MakeShared<FJsonObject>();
						EDataObj->SetBoolField(TEXT("bLocalSpace"), bLocal);
						EDataObj->SetBoolField(TEXT("bInterpolatedSpawning"), bInterp);
						FNiagaraExt_EmitterData EData;
						EData.PropertyValues = SerializeJsonObj(EDataObj);
						UNiagaraExternalEditUtilities::SetEmitterData(FNiagaraExt_StackItemReference(System, EmName), EData, Ctx);
					}

					// Remove unwanted template modules
					const TArray<TSharedPtr<FJsonValue>>* ExplicitRm = nullptr;
					const bool bHasExplicitRm = EmObj->TryGetArrayField(TEXT("rm"), ExplicitRm);
					if (bIsNewEmitter || bHasExplicitRm)
					{
						TSet<FName> ToRemove;
						if (bHasExplicitRm)
						{
							for (const TSharedPtr<FJsonValue>& V : *ExplicitRm)
							{
								ToRemove.Add(FName(*V->AsString()));
							}
						}
						else
						{
							bool bKeepPhysics = false;
							EmObj->TryGetBoolField(TEXT("keep_physics"), bKeepPhysics);
							ToRemove = { TEXT("ShapeLocation"), TEXT("AddVelocity"), TEXT("ScaleSpriteSize"), TEXT("ScaleColor") };
							if (!bKeepPhysics)
							{
								ToRemove.Add(TEXT("GravityForce"));
								ToRemove.Add(TEXT("Drag"));
							}
						}

						if (!ToRemove.IsEmpty())
						{
							FNiagaraExt_EmitterTopology EmTopo;
							UNiagaraExternalEditUtilities::GetEmitterTopology(FNiagaraExt_StackItemReference(System, EmName), EmTopo, Ctx);
							auto StripFromStack = [&](const FNiagaraExt_ScriptStackTopology& Stack, FName StackName)
							{
								for (const FNiagaraExt_ModuleTopology& M : Stack.Modules)
								{
									if (ToRemove.Contains(M.ModuleName))
									{
										UNiagaraExternalEditUtilities::RemoveModule(FNiagaraExt_StackItemReference(System, EmName, StackName, M.ModuleName), Ctx);
									}
								}
							};
							StripFromStack(EmTopo.ParticleSpawnScript, TEXT("ParticleSpawnScript"));
							StripFromStack(EmTopo.ParticleUpdateScript, TEXT("ParticleUpdateScript"));
						}
					}

					// Loop Behavior & Duration
					FString LoopMode;
					const bool bHasExplicitLoop = EmObj->TryGetStringField(TEXT("loop"), LoopMode);
					if (bIsNewEmitter || bHasExplicitLoop)
					{
						if (!bHasExplicitLoop)
						{
							LoopMode = bHasCount ? TEXT("Once") : TEXT("Infinite");
						}
						const FString EnumVal = LoopMode.Equals(TEXT("Once"), ESearchCase::IgnoreCase)
							? TEXT("ENiagara_EmitterStateOptions::NewEnumerator1")
							: TEXT("ENiagara_EmitterStateOptions::NewEnumerator0");
						SetInputEnum(System, EmName, TEXT("EmitterUpdateScript"), TEXT("EmitterState"), TEXT("Loop Behavior"),
							TEXT("/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions"), EnumVal, LoopMode, Ctx);
					}
					double LoopDur = 0.0;
					if (EmObj->TryGetNumberField(TEXT("loop_dur"), LoopDur))
					{
						SetInputFloat(System, EmName, TEXT("EmitterUpdateScript"), TEXT("EmitterState"), TEXT("Loop Duration"), static_cast<float>(LoopDur), Ctx);
					}

					// Spawn Count or SpawnRate
					if (bHasCount)
					{
						const TSharedPtr<FJsonValue> CVal = EmObj->TryGetField(TEXT("count"));
						if (CVal->Type == EJson::Number)
						{
							SetInputInt(System, EmName, TEXT("EmitterUpdateScript"), TEXT("SpawnBurst_Instantaneous"), TEXT("Spawn Count"), static_cast<int32>(CVal->AsNumber()), Ctx);
						}
						else
						{
							SetInputHlsl(System, EmName, TEXT("EmitterUpdateScript"), TEXT("SpawnBurst_Instantaneous"), TEXT("Spawn Count"), CVal->AsString(), Ctx);
						}
						double SpawnTime = 0.0;
						if (EmObj->TryGetNumberField(TEXT("spawn_time"), SpawnTime))
						{
							SetInputFloat(System, EmName, TEXT("EmitterUpdateScript"), TEXT("SpawnBurst_Instantaneous"), TEXT("Spawn Time"), static_cast<float>(SpawnTime), Ctx);
						}
					}
					if (bHasRate)
					{
						const TSharedPtr<FJsonValue> RVal = EmObj->TryGetField(TEXT("rate"));
						if (RVal->Type == EJson::Number)
						{
							SetInputFloat(System, EmName, TEXT("EmitterUpdateScript"), TEXT("SpawnRate"), TEXT("SpawnRate"), static_cast<float>(RVal->AsNumber()), Ctx);
						}
						else
						{
							SetInputHlsl(System, EmName, TEXT("EmitterUpdateScript"), TEXT("SpawnRate"), TEXT("SpawnRate"), RVal->AsString(), Ctx);
						}
					}

					// Arbitrary module inputs array ("inputs": [{"script":..., "module":..., "input":..., "hlsl"|"float"|"int"|"bool":...}])
					const TArray<TSharedPtr<FJsonValue>>* ExtraInputs = nullptr;
					if (EmObj->TryGetArrayField(TEXT("inputs"), ExtraInputs))
					{
						for (const TSharedPtr<FJsonValue>& IV : *ExtraInputs)
						{
							const TSharedPtr<FJsonObject> IO = IV->AsObject();
							if (!IO.IsValid()) continue;
							const FName Sc(*IO->GetStringField(TEXT("script")));
							const FName Md(*IO->GetStringField(TEXT("module")));
							const FName In(*IO->GetStringField(TEXT("input")));
							FString HlslStr;
							double NumVal = 0.0;
							bool bBoolVal = false;
							if (IO->TryGetStringField(TEXT("hlsl"), HlslStr))
							{
								SetInputHlsl(System, EmName, Sc, Md, In, HlslStr, Ctx);
							}
							else if (IO->TryGetNumberField(TEXT("float"), NumVal))
							{
								SetInputFloat(System, EmName, Sc, Md, In, static_cast<float>(NumVal), Ctx);
							}
							else if (IO->TryGetNumberField(TEXT("int"), NumVal))
							{
								SetInputInt(System, EmName, Sc, Md, In, static_cast<int32>(NumVal), Ctx);
							}
							else if (IO->TryGetBoolField(TEXT("bool"), bBoolVal))
							{
								SetInputBool(System, EmName, Sc, Md, In, bBoolVal, Ctx);
							}
						}
					}

					// ParticleSpawn & ParticleUpdate SetParameters (including optional "life" shortcut -> Particles.Lifetime)
					TSharedPtr<FJsonObject> MergedSpawn = MakeShared<FJsonObject>();
					if (const TSharedPtr<FJsonValue> LifeVal = EmObj->TryGetField(TEXT("life")))
					{
						MergedSpawn->SetField(TEXT("Particles.Lifetime"), LifeVal);
					}
					const TSharedPtr<FJsonObject>* SpawnObj = nullptr;
					if (EmObj->TryGetObjectField(TEXT("spawn"), SpawnObj) && SpawnObj->IsValid())
					{
						for (const TPair<FString, TSharedPtr<FJsonValue>>& KV : (*SpawnObj)->Values)
						{
							MergedSpawn->SetField(KV.Key, KV.Value);
						}
					}
					if (!MergedSpawn->Values.IsEmpty())
					{
						ApplySetParametersJson(System, EmName, TEXT("ParticleSpawnScript"), MergedSpawn, Ctx);
					}
					const TSharedPtr<FJsonObject>* UpdateObj = nullptr;
					if (EmObj->TryGetObjectField(TEXT("update"), UpdateObj))
					{
						ApplySetParametersJson(System, EmName, TEXT("ParticleUpdateScript"), *UpdateObj, Ctx);
					}

					// Renderer shorthand + optional "rend" merge
					const bool bHasRendShorthand = EmObj->HasField(TEXT("mat")) || EmObj->HasField(TEXT("mesh")) || EmObj->HasField(TEXT("renderer")) ||
						EmObj->HasField(TEXT("rend")) || EmObj->HasField(TEXT("sort")) || EmObj->HasField(TEXT("align")) ||
						EmObj->HasField(TEXT("facing")) || EmObj->HasField(TEXT("pivot")) || EmObj->HasField(TEXT("subuv")) || EmObj->HasField(TEXT("tiling"));

					if (bHasRendShorthand)
					{
						FString RendKind;
						if (!EmObj->TryGetStringField(TEXT("renderer"), RendKind))
						{
							if (EmObj->HasField(TEXT("mesh")))
							{
								RendKind = TEXT("mesh");
							}
							else if (EmObj->HasField(TEXT("tiling")) || EmObj->HasField(TEXT("shape")) || EmObj->HasField(TEXT("ribbon_id")))
							{
								RendKind = TEXT("ribbon");
							}
							else
							{
								// Keep existing renderer class if patching without explicit kind, else sprite
								FNiagaraExt_EmitterTopology CurTopo;
								UNiagaraExternalEditUtilities::GetEmitterTopology(FNiagaraExt_StackItemReference(System, EmName), CurTopo, Ctx);
								if (!CurTopo.Renderers.IsEmpty() && CurTopo.Renderers[0].RendererClass)
								{
									const FString CurCls = CurTopo.Renderers[0].RendererClass->GetName();
									if (CurCls.Contains(TEXT("Mesh"))) RendKind = TEXT("mesh");
									else if (CurCls.Contains(TEXT("Ribbon"))) RendKind = TEXT("ribbon");
									else if (CurCls.Contains(TEXT("Light"))) RendKind = TEXT("light");
									else RendKind = TEXT("sprite");
								}
								else
								{
									RendKind = TEXT("sprite");
								}
							}
						}
						RendKind = RendKind.ToLower();

						TSubclassOf<UNiagaraRendererProperties> WantClass = UNiagaraSpriteRendererProperties::StaticClass();
						if (RendKind == TEXT("mesh")) WantClass = UNiagaraMeshRendererProperties::StaticClass();
						else if (RendKind == TEXT("ribbon")) WantClass = UNiagaraRibbonRendererProperties::StaticClass();
						else if (RendKind == TEXT("light")) WantClass = UNiagaraLightRendererProperties::StaticClass();

						FNiagaraExt_EmitterTopology CurTopo;
						UNiagaraExternalEditUtilities::GetEmitterTopology(FNiagaraExt_StackItemReference(System, EmName), CurTopo, Ctx);
						const bool bClassMatches = (!CurTopo.Renderers.IsEmpty() && CurTopo.Renderers[0].RendererClass == WantClass);
						if (!bClassMatches)
						{
							for (int32 RI = CurTopo.Renderers.Num() - 1; RI >= 0; --RI)
							{
								FNiagaraExt_StackItemReference RmRef(System, EmName);
								RmRef.RendererIndex = CurTopo.Renderers[RI].RendererIndex;
								UNiagaraExternalEditUtilities::RemoveRenderer(RmRef, Ctx);
							}
							FNiagaraExt_RendererRef AddedRef;
							UNiagaraExternalEditUtilities::AddRenderer(FNiagaraExt_StackItemReference(System, EmName), WantClass, AddedRef, Ctx);
						}

						TSharedPtr<FJsonObject> RProps = MakeShared<FJsonObject>();
						FString MatIn;
						FString ResolvedMat;
						if (EmObj->TryGetStringField(TEXT("mat"), MatIn) && !MatIn.IsEmpty())
						{
							ResolvedMat = ResolveAssetInternal(MatIn, TEXT("Material"));
							if (ResolvedMat.IsEmpty())
							{
								Ctx.Error(FText::FromString(FString::Printf(TEXT("Material not found in AssetRegistry: %s"), *MatIn)));
							}
						}

						if (RendKind == TEXT("mesh"))
						{
							FString MeshIn;
							if (EmObj->TryGetStringField(TEXT("mesh"), MeshIn) && !MeshIn.IsEmpty())
							{
								const FString ResolvedMesh = ResolveAssetInternal(MeshIn, TEXT("StaticMesh"));
								if (ResolvedMesh.IsEmpty())
								{
									Ctx.Error(FText::FromString(FString::Printf(TEXT("StaticMesh not found in AssetRegistry: %s"), *MeshIn)));
								}
								else
								{
									TSharedPtr<FJsonObject> MeshEntry = MakeShared<FJsonObject>();
									MeshEntry->SetObjectField(TEXT("mesh"), MakeRefObj(ResolvedMesh));
									const TArray<TSharedPtr<FJsonValue>>* MRot = nullptr;
									if (EmObj->TryGetArrayField(TEXT("mesh_rot"), MRot) && MRot->Num() >= 3)
									{
										TSharedPtr<FJsonObject> RotO = MakeShared<FJsonObject>();
										RotO->SetNumberField(TEXT("pitch"), (*MRot)[0]->AsNumber());
										RotO->SetNumberField(TEXT("yaw"), (*MRot)[1]->AsNumber());
										RotO->SetNumberField(TEXT("roll"), (*MRot)[2]->AsNumber());
										MeshEntry->SetObjectField(TEXT("rotation"), RotO);
									}
									TArray<TSharedPtr<FJsonValue>> MeshesArr;
									MeshesArr.Add(MakeShared<FJsonValueObject>(MeshEntry));
									RProps->SetArrayField(TEXT("Meshes"), MeshesArr);
								}
							}
							if (!ResolvedMat.IsEmpty())
							{
								RProps->SetBoolField(TEXT("bOverrideMaterials"), true);
								TSharedPtr<FJsonObject> OvEntry = MakeShared<FJsonObject>();
								OvEntry->SetObjectField(TEXT("explicitMat"), MakeRefObj(ResolvedMat));
								TArray<TSharedPtr<FJsonValue>> OvArr;
								OvArr.Add(MakeShared<FJsonValueObject>(OvEntry));
								RProps->SetArrayField(TEXT("OverrideMaterials"), OvArr);
							}
							FString FacingStr;
							if (EmObj->TryGetStringField(TEXT("facing"), FacingStr))
							{
								RProps->SetStringField(TEXT("FacingMode"), FacingStr);
							}
							const TArray<TSharedPtr<FJsonValue>>* LAxis = nullptr;
							if (EmObj->TryGetArrayField(TEXT("locked_axis"), LAxis) && LAxis->Num() >= 3)
							{
								RProps->SetBoolField(TEXT("bLockedAxisEnable"), true);
								TSharedPtr<FJsonObject> AxO = MakeShared<FJsonObject>();
								AxO->SetNumberField(TEXT("x"), (*LAxis)[0]->AsNumber());
								AxO->SetNumberField(TEXT("y"), (*LAxis)[1]->AsNumber());
								AxO->SetNumberField(TEXT("z"), (*LAxis)[2]->AsNumber());
								RProps->SetObjectField(TEXT("LockedAxis"), AxO);
							}
							RProps->SetStringField(TEXT("SortMode"), TEXT("ViewDepth"));
						}
						else if (RendKind == TEXT("ribbon"))
						{
							if (!ResolvedMat.IsEmpty())
							{
								RProps->SetObjectField(TEXT("Material"), MakeRefObj(ResolvedMat));
							}
							FString FacingStr;
							if (EmObj->TryGetStringField(TEXT("facing"), FacingStr))
							{
								RProps->SetStringField(TEXT("FacingMode"), FacingStr);
							}
							FString ShapeStr;
							if (EmObj->TryGetStringField(TEXT("shape"), ShapeStr))
							{
								RProps->SetStringField(TEXT("Shape"), ShapeStr);
							}
							double MPCount = 0.0;
							if (EmObj->TryGetNumberField(TEXT("multi_planes"), MPCount))
							{
								RProps->SetNumberField(TEXT("MultiPlaneCount"), static_cast<int32>(MPCount));
							}
							double WSeg = 0.0;
							if (EmObj->TryGetNumberField(TEXT("width_seg"), WSeg))
							{
								RProps->SetNumberField(TEXT("WidthSegmentationCount"), static_cast<int32>(WSeg));
							}
							double Tiling = 0.0;
							if (EmObj->TryGetNumberField(TEXT("tiling"), Tiling))
							{
								TSharedPtr<FJsonObject> UV0 = MakeShared<FJsonObject>();
								UV0->SetStringField(TEXT("distributionMode"), TEXT("ScaledUsingRibbonSegmentLength"));
								UV0->SetNumberField(TEXT("tilingLength"), Tiling);
								RProps->SetObjectField(TEXT("UV0Settings"), UV0);
							}
							FString RibIdAttr;
							if (EmObj->TryGetStringField(TEXT("ribbon_id"), RibIdAttr) && !RibIdAttr.IsEmpty())
							{
								RibbonIdJobs.Add(EmNameStr + TEXT("|") + RibIdAttr);
							}
						}
						else if (RendKind == TEXT("light"))
						{
							// Light renderer ("renderer": "light"): no material. Radius comes from Particles.LightRadius, color from Particles.Color.
							// Renderer properties (RadiusScale, DefaultExponent, ColorAdd, bUseInverseSquaredFalloff ...) go through "rend".
						}
						else // sprite
						{
							if (!ResolvedMat.IsEmpty())
							{
								RProps->SetObjectField(TEXT("Material"), MakeRefObj(ResolvedMat));
							}
							FString AlignStr;
							if (EmObj->TryGetStringField(TEXT("align"), AlignStr))
							{
								RProps->SetStringField(TEXT("Alignment"), AlignStr);
							}
							FString FacingStr;
							if (EmObj->TryGetStringField(TEXT("facing"), FacingStr))
							{
								RProps->SetStringField(TEXT("FacingMode"), FacingStr);
							}
							const TArray<TSharedPtr<FJsonValue>>* Piv = nullptr;
							if (EmObj->TryGetArrayField(TEXT("pivot"), Piv) && Piv->Num() >= 2)
							{
								TSharedPtr<FJsonObject> PO = MakeShared<FJsonObject>();
								PO->SetNumberField(TEXT("x"), (*Piv)[0]->AsNumber());
								PO->SetNumberField(TEXT("y"), (*Piv)[1]->AsNumber());
								RProps->SetObjectField(TEXT("PivotInUVSpace"), PO);
							}
							const TArray<TSharedPtr<FJsonValue>>* SubUV = nullptr;
							if (EmObj->TryGetArrayField(TEXT("subuv"), SubUV) && SubUV->Num() >= 2)
							{
								TSharedPtr<FJsonObject> SO = MakeShared<FJsonObject>();
								SO->SetNumberField(TEXT("x"), (*SubUV)[0]->AsNumber());
								SO->SetNumberField(TEXT("y"), (*SubUV)[1]->AsNumber());
								RProps->SetObjectField(TEXT("SubImageSize"), SO);
							}
							RProps->SetStringField(TEXT("SortMode"), TEXT("ViewDepth"));
						}

						FString ExplicitSortMode;
						if (EmObj->TryGetStringField(TEXT("sort_mode"), ExplicitSortMode))
						{
							RProps->SetStringField(TEXT("SortMode"), ExplicitSortMode);
						}
						double SortHint = 0.0;
						if (EmObj->TryGetNumberField(TEXT("sort"), SortHint))
						{
							RProps->SetNumberField(TEXT("SortOrderHint"), static_cast<int32>(SortHint));
						}

						const TSharedPtr<FJsonObject>* ExtraRend = nullptr;
						if (EmObj->TryGetObjectField(TEXT("rend"), ExtraRend) && ExtraRend->IsValid())
						{
							for (const TPair<FString, TSharedPtr<FJsonValue>>& KV : (*ExtraRend)->Values)
							{
								RProps->SetField(KV.Key, KV.Value);
							}
						}

						if (!RProps->Values.IsEmpty())
						{
							FNiagaraExt_StackItemReference RRef(System, EmName);
							RRef.RendererIndex = 0;
							FNiagaraExt_RendererData RData;
							RData.PropertyValues = SerializeJsonObj(RProps);
							UNiagaraExternalEditUtilities::SetRendererData(RRef, RData, Ctx);
						}
					}
					++ProcessedEmitters;
				}
			}

			// Auto-configure SystemState Loop Behavior ("sys_loop": "Once" | "Infinite", or auto "Once" if all emitters are burst-only)
			FString SysLoop;
			const bool bHasExplicitSysLoop = SysObj->TryGetStringField(TEXT("sys_loop"), SysLoop);
			if (bRebuild || bHasExplicitSysLoop)
			{
				if (!bHasExplicitSysLoop)
				{
					SysLoop = (!bAnyInfiniteEmitter && ProcessedEmitters > 0) ? TEXT("Once") : TEXT("Infinite");
				}
				const FString SysEnumVal = SysLoop.Equals(TEXT("Once"), ESearchCase::IgnoreCase)
					? TEXT("ENiagara_EmitterStateOptions::NewEnumerator1")
					: TEXT("ENiagara_EmitterStateOptions::NewEnumerator0");
				SetInputEnum(System, NAME_None, TEXT("SystemUpdateScript"), TEXT("SystemState"), TEXT("Loop Behavior"),
					TEXT("/Niagara/Enums/ENiagara_EmitterStateOptions.ENiagara_EmitterStateOptions"), SysEnumVal, SysLoop, Ctx);
			}

			Report->SetNumberField(TEXT("processed_emitters"), ProcessedEmitters);
			if (Ctx.HasErrors())
			{
				Report->SetStringField(TEXT("context_errors"), FormatContextErrors(Ctx.Errors));
			}
		}

		// Apply any int32 Ribbon ID bindings after ViewModel edit scope closes
		for (const FString& Job : RibbonIdJobs)
		{
			FString EmPart, AttrPart;
			if (Job.Split(TEXT("|"), &EmPart, &AttrPart))
			{
				UROPNiagaraEditorLibrary::SetRibbonIdBinding(System, FName(*EmPart), FName(*AttrPart), true);
			}
		}

		// Force full compile + wait per system so EmitterCompiledData and SystemSpawn/Update VM attributes are synchronized
		System->RequestCompile(/*bForce=*/true);
		System->WaitForCompilationComplete(/*bIncludingGPUShaders=*/true, /*bShowProgress=*/false);

		FNiagaraExt_SystemCompileState CompileState;
		{
			FNiagaraExternalEditContext DiagCtx(System);
			UNiagaraExternalEditUtilities::GetSystemCompileState(System, CompileState, DiagCtx);
		}
		// DiagCtx teardown creates/destroys a transient ViewModel which can queue an async compile request; drain it before saving!
		if (System->HasOutstandingCompilationRequests(true))
		{
			System->WaitForCompilationComplete(/*bIncludingGPUShaders=*/true, /*bShowProgress=*/false);
		}

		Report->SetBoolField(TEXT("is_ready_to_run"), System->IsReadyToRun());
		Report->SetBoolField(TEXT("has_outstanding_compiles"), System->HasOutstandingCompilationRequests(true));
		Report->SetNumberField(TEXT("num_emitter_handles"), System->GetEmitterHandles().Num());
		Report->SetNumberField(TEXT("num_emitter_compiled_data"), System->GetEmitterCompiledData().Num());
		if (System->GetSystemSpawnScript() && System->GetSystemUpdateScript())
		{
			Report->SetBoolField(TEXT("sys_spawn_pending"), System->GetSystemSpawnScript()->IsScriptCompilationPending(false));
			Report->SetBoolField(TEXT("sys_update_pending"), System->GetSystemUpdateScript()->IsScriptCompilationPending(false));
			Report->SetBoolField(TEXT("sys_attrs_match"),
				System->GetSystemSpawnScript()->GetVMExecutableData().Attributes == System->GetSystemUpdateScript()->GetVMExecutableData().Attributes);
		}

		TArray<TSharedPtr<FJsonValue>> ErrList;
		for (const FNiagaraExt_ScriptCompileInfo& SC : CompileState.Scripts)
		{
			if (!SC.ErrorSummary.IsEmpty())
			{
				ErrList.Add(MakeShared<FJsonValueString>(FString::Printf(TEXT("%s.%s: %s"), *SC.EmitterName.ToString(), *SC.ScriptName.ToString(), *SC.ErrorSummary)));
			}
		}
		Report->SetBoolField(TEXT("has_compile_errors"), CompileState.bHasErrors);
		if (!ErrList.IsEmpty())
		{
			Report->SetArrayField(TEXT("compile_errors"), ErrList);
		}

		bool bWantSave = true;
		SysObj->TryGetBoolField(TEXT("save"), bWantSave);
		bool bSaved = false;
		if (bWantSave && !CompileState.bHasErrors && !Report->HasField(TEXT("context_errors")))
		{
			FString SaveErr;
			bSaved = SaveNiagaraPackageWithSourceControl(System, SaveErr);
			if (!SaveErr.IsEmpty())
			{
				Report->SetStringField(TEXT("save_error"), SaveErr);
			}
		}

		Report->SetBoolField(TEXT("ok"), !CompileState.bHasErrors && !Report->HasField(TEXT("context_errors")));
		Report->SetBoolField(TEXT("created"), bWasCreated);
		Report->SetBoolField(TEXT("saved"), bSaved);
		Report->SetNumberField(TEXT("elapsed_ms"), FMath::RoundToInt((FPlatformTime::Seconds() - StartSec) * 1000.0));
		return Report;
	}
}

FString UROPNiagaraEditorLibrary::WaitForShaderCompilation()
{
	const double Start = FPlatformTime::Seconds();
	bool bWasCompiling = false;
	if (GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		bWasCompiling = true;
		GShaderCompilingManager->FinishAllCompilation();
	}
	const int32 ElapsedMs = FMath::RoundToInt((FPlatformTime::Seconds() - Start) * 1000.0);
	return FString::Printf(TEXT("{\"waited\": %s, \"elapsed_ms\": %d}"), bWasCompiling ? TEXT("true") : TEXT("false"), ElapsedMs);
}

FString UROPNiagaraEditorLibrary::ResolveAssetPath(const FString& NameOrPath, const FString& ExpectedClassName)
{
	return ROPNiagaraBuilder::ResolveAssetInternal(NameOrPath, ExpectedClassName);
}

FString UROPNiagaraEditorLibrary::BuildOrPatchSystemsFromJson(const FString& SpecJson)
{
	using namespace ROPNiagaraBuilder;
	const double BatchStart = FPlatformTime::Seconds();

	TSharedPtr<FJsonValue> RootVal;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(SpecJson);
	if (!FJsonSerializer::Deserialize(Reader, RootVal) || !RootVal.IsValid())
	{
		return TEXT("{\"ok\": false, \"error\": \"Invalid JSON passed to BuildOrPatchSystemsFromJson\"}");
	}

	TArray<TSharedPtr<FJsonObject>> SystemSpecs;
	bool bWaitShaders = true;

	if (RootVal->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& V : RootVal->AsArray())
		{
			if (V->Type == EJson::Object)
			{
				SystemSpecs.Add(V->AsObject());
			}
		}
	}
	else if (RootVal->Type == EJson::Object)
	{
		const TSharedPtr<FJsonObject> RootObj = RootVal->AsObject();
		RootObj->TryGetBoolField(TEXT("wait_shaders"), bWaitShaders);
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (RootObj->TryGetArrayField(TEXT("systems"), Arr))
		{
			for (const TSharedPtr<FJsonValue>& V : *Arr)
			{
				if (V->Type == EJson::Object)
				{
					SystemSpecs.Add(V->AsObject());
				}
			}
		}
		else
		{
			SystemSpecs.Add(RootObj);
		}
	}

	TArray<TSharedPtr<FJsonValue>> Results;
	bool bAllOk = true;
	for (const TSharedPtr<FJsonObject>& Spec : SystemSpecs)
	{
		TSharedPtr<FJsonObject> Res = ProcessOneSystem(Spec);
		bool bSysOk = false;
		Res->TryGetBoolField(TEXT("ok"), bSysOk);
		if (!bSysOk)
		{
			bAllOk = false;
		}
		Results.Add(MakeShared<FJsonValueObject>(Res));
	}

	int32 ShaderWaitMs = 0;
	if (bWaitShaders && GShaderCompilingManager && GShaderCompilingManager->IsCompiling())
	{
		const double S0 = FPlatformTime::Seconds();
		GShaderCompilingManager->FinishAllCompilation();
		ShaderWaitMs = FMath::RoundToInt((FPlatformTime::Seconds() - S0) * 1000.0);
	}

	TSharedPtr<FJsonObject> Out = MakeShared<FJsonObject>();
	Out->SetBoolField(TEXT("ok"), bAllOk);
	Out->SetNumberField(TEXT("system_count"), Results.Num());
	Out->SetNumberField(TEXT("shader_wait_ms"), ShaderWaitMs);
	Out->SetNumberField(TEXT("total_elapsed_ms"), FMath::RoundToInt((FPlatformTime::Seconds() - BatchStart) * 1000.0));
	Out->SetArrayField(TEXT("results"), Results);
	return SerializeJsonObj(Out);
}
