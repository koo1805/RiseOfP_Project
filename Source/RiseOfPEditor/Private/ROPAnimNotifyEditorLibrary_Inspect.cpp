#include "ROPAnimNotifyEditorLibrary.h"

#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Modules/ModuleManager.h"
#include "NiagaraEmitter.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraMeshRendererProperties.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraSpriteRendererProperties.h"
#include "NiagaraSystem.h"
#include "ROPNiagaraEditorLibrary.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace ROPMontageInspect
{
	double JNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Field, double Def = 0.0)
	{
		double V = Def;
		return (O.IsValid() && O->TryGetNumberField(Field, V)) ? V : Def;
	}

	FString JTypeOfRef(const TSharedPtr<FJsonObject>& Ref)
	{
		FString N;
		if (!Ref.IsValid() || !Ref->TryGetStringField(TEXT("ObjectName"), N))
		{
			return FString();
		}
		int32 Q = INDEX_NONE;
		return N.FindChar(TEXT('\''), Q) ? N.Left(Q) : FString();
	}

	FString JShortRef(const TSharedPtr<FJsonObject>& Ref)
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

	// "LiesofP/Content/A/B/Name.123" -> "/Game/A/B/Name"
	FString JGamePkgOf(const TSharedPtr<FJsonObject>& Ref)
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
		return TEXT("/Game/") + P;
	}

	FString PkgToFModelJson(const FString& GamePkgPath, const FString& FModelRoot)
	{
		FString Rel = GamePkgPath;
		int32 Dot = INDEX_NONE;
		int32 Slash = INDEX_NONE;
		Rel.FindLastChar(TEXT('.'), Dot);
		Rel.FindLastChar(TEXT('/'), Slash);
		if (Dot != INDEX_NONE && Dot > Slash)
		{
			Rel = Rel.Left(Dot);
		}
		Rel.RemoveFromStart(TEXT("/Game/"));
		FString Root = FModelRoot;
		Root.ReplaceInline(TEXT("\\"), TEXT("/"));
		if (!Root.EndsWith(TEXT("/")))
		{
			Root += TEXT("/");
		}
		return Root + Rel + TEXT(".json");
	}

	void MapKnownProjectileFx(const FString& CodeName, TArray<FString>& OutNiagaraPkgs)
	{
		static const FString BossFx = TEXT("/Game/ArtAsset/FX/03_Monster/1_Boss/Arlecchino/");
		if (CodeName.Contains(TEXT("Wave1_Fan240")) || CodeName.Contains(TEXT("Wave2_Fan60")))
		{
			OutNiagaraPkgs.AddUnique(BossFx + TEXT("NS_Arlecchino_AreaAura_01_KMH"));
			OutNiagaraPkgs.AddUnique(BossFx + TEXT("NS_Arlecchino_GroundExplosion_01_KMH"));
		}
		else if (CodeName.Contains(TEXT("Wave2_Fan360")))
		{
			OutNiagaraPkgs.AddUnique(BossFx + TEXT("NS_Arlecchino_AreaAura_02_KMH"));
			OutNiagaraPkgs.AddUnique(BossFx + TEXT("NS_Arlecchino_GroundExplosion_02_KMH"));
		}
		else if (CodeName.Contains(TEXT("BloodBullet_FixSpawn")))
		{
			OutNiagaraPkgs.AddUnique(BossFx + TEXT("NS_Arlecchino_Projectile_01_KMH"));
			OutNiagaraPkgs.AddUnique(BossFx + TEXT("NS_Arlecchino_Projectile_02_KMH"));
		}
	}

	FString SummarizeNiagaraSystem(const FString& SysPkgPath, const FString& FModelRoot, TArray<FString>& OutMeshPkgs)
	{
		const FString AssetName = FPaths::GetBaseFilename(SysPkgPath);
		const FString ObjPath = SysPkgPath + TEXT(".") + AssetName;
		UNiagaraSystem* Sys = LoadObject<UNiagaraSystem>(nullptr, *ObjPath, nullptr, LOAD_NoWarn | LOAD_Quiet);

		FString Out = FString::Printf(TEXT("  [%s] (%s)\n"), *AssetName, *SysPkgPath);
		if (!Sys)
		{
			Out += TEXT("    UE: MISSING_IN_UE\n");
		}
		else
		{
			TArray<FString> EmDescs;
			for (const FNiagaraEmitterHandle& H : Sys->GetEmitterHandles())
			{
				FString RInfo;
				if (FVersionedNiagaraEmitterData* EData = H.GetEmitterData())
				{
					for (UNiagaraRendererProperties* R : EData->GetRenderers())
					{
						if (!R) continue;
						const FName Cls = R->GetClass()->GetFName();
						if (Cls == TEXT("NiagaraSpriteRendererProperties"))
						{
							const auto* SR = static_cast<const UNiagaraSpriteRendererProperties*>(R);
							RInfo = FString::Printf(TEXT("Sprite(%s)"), SR->Material ? *SR->Material->GetName() : TEXT("None"));
						}
						else if (Cls == TEXT("NiagaraRibbonRendererProperties"))
						{
							const auto* RR = static_cast<const UNiagaraRibbonRendererProperties*>(R);
							RInfo = FString::Printf(TEXT("Ribbon(%s)"), RR->Material ? *RR->Material->GetName() : TEXT("None"));
						}
						else if (Cls == TEXT("NiagaraMeshRendererProperties"))
						{
							const auto* MR = static_cast<const UNiagaraMeshRendererProperties*>(R);
							FString MName = TEXT("None");
							if (!MR->Meshes.IsEmpty() && MR->Meshes[0].Mesh)
							{
								MName = MR->Meshes[0].Mesh->GetName();
								OutMeshPkgs.AddUnique(MR->Meshes[0].Mesh->GetOutermost()->GetName());
							}
							FString MatName = TEXT("Default");
							if (MR->bOverrideMaterials && !MR->OverrideMaterials.IsEmpty() && MR->OverrideMaterials[0].ExplicitMat)
							{
								MatName = MR->OverrideMaterials[0].ExplicitMat->GetName();
							}
							RInfo = FString::Printf(TEXT("Mesh(%s | %s)"), *MName, *MatName);
						}
					}
					EmDescs.Add(FString::Printf(TEXT("%s%s:%s"),
						*H.GetName().ToString(),
						EData->bLocalSpace ? TEXT("(L)") : TEXT(""),
						*RInfo));
				}
			}
			FString UPs = UROPNiagaraEditorLibrary::DescribeUserParameters(Sys).Replace(TEXT("\n"), TEXT(", "));
			UPs.RemoveFromEnd(TEXT(", "));
			Out += FString::Printf(TEXT("    UE (%d emitters): %s\n"), Sys->GetEmitterHandles().Num(), *FString::Join(EmDescs, TEXT(" | ")));
			if (!UPs.IsEmpty() && UPs != TEXT("no user parameters"))
			{
				Out += FString::Printf(TEXT("    UE UserParams: %s\n"), *UPs);
			}
		}

		// Parse FModel NiagaraSystem JSON if available
		const FString NsJsonPath = PkgToFModelJson(SysPkgPath, FModelRoot);
		FString JsonText;
		TArray<TSharedPtr<FJsonValue>> Root;
		if (FFileHelper::LoadFileToString(JsonText, *NsJsonPath) && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText), Root))
		{
			TMap<FString, TSharedPtr<FJsonObject>> ByName;
			TArray<FString> OrigEmitters;
			TArray<FString> OrigMats;
			TArray<FString> OrigMeshes;

			for (const TSharedPtr<FJsonValue>& V : Root)
			{
				const TSharedPtr<FJsonObject> O = V->AsObject();
				if (!O.IsValid()) continue;
				FString Type, Name;
				O->TryGetStringField(TEXT("Type"), Type);
				O->TryGetStringField(TEXT("Name"), Name);
				ByName.Add(Name, O);

				const TSharedPtr<FJsonObject>* Props = nullptr;
				O->TryGetObjectField(TEXT("Properties"), Props);

				if (Type == TEXT("NiagaraSystem") && Props)
				{
					const TArray<TSharedPtr<FJsonValue>>* Handles = nullptr;
					if ((*Props)->TryGetArrayField(TEXT("EmitterHandles"), Handles))
					{
						for (const TSharedPtr<FJsonValue>& HV : *Handles)
						{
							const TSharedPtr<FJsonObject> HO = HV->AsObject();
							FString EName;
							bool bEnabled = true;
							HO->TryGetStringField(TEXT("Name"), EName);
							HO->TryGetBoolField(TEXT("bIsEnabled"), bEnabled);
							if (bEnabled && !EName.IsEmpty())
							{
								OrigEmitters.Add(EName);
							}
						}
					}
				}
				else if (Type.Contains(TEXT("RendererProperties")) && Props)
				{
					FString Outer;
					O->TryGetStringField(TEXT("Outer"), Outer);
					const TSharedPtr<FJsonObject>* MatRef = nullptr;
					if ((*Props)->TryGetObjectField(TEXT("Material"), MatRef))
					{
						const FString MShort = JShortRef(*MatRef);
						if (!MShort.IsEmpty()) OrigMats.AddUnique(Outer + TEXT(":") + MShort);
					}
					const TArray<TSharedPtr<FJsonValue>>* OvMats = nullptr;
					if ((*Props)->TryGetArrayField(TEXT("OverrideMaterials"), OvMats))
					{
						for (const TSharedPtr<FJsonValue>& MV : *OvMats)
						{
							const TSharedPtr<FJsonObject>* ExRef = nullptr;
							if (MV->AsObject().IsValid() && MV->AsObject()->TryGetObjectField(TEXT("ExplicitMat"), ExRef))
							{
								const FString MShort = JShortRef(*ExRef);
								if (!MShort.IsEmpty()) OrigMats.AddUnique(Outer + TEXT(":") + MShort);
							}
						}
					}
					const TArray<TSharedPtr<FJsonValue>>* Meshes = nullptr;
					if ((*Props)->TryGetArrayField(TEXT("Meshes"), Meshes))
					{
						for (const TSharedPtr<FJsonValue>& MeshV : *Meshes)
						{
							const TSharedPtr<FJsonObject>* MRef = nullptr;
							if (MeshV->AsObject().IsValid() && MeshV->AsObject()->TryGetObjectField(TEXT("Mesh"), MRef))
							{
								const FString MPkg = JGamePkgOf(*MRef);
								if (!MPkg.IsEmpty())
								{
									OrigMeshes.AddUnique(Outer + TEXT(":") + FPaths::GetBaseFilename(MPkg));
									OutMeshPkgs.AddUnique(MPkg);
								}
							}
						}
					}
				}
			}

			Out += FString::Printf(TEXT("    FModel (%d emitters): [%s]\n"), OrigEmitters.Num(), *FString::Join(OrigEmitters, TEXT(", ")));
			if (!OrigMats.IsEmpty())
			{
				Out += FString::Printf(TEXT("    FModel Materials: %s\n"), *FString::Join(OrigMats, TEXT(" | ")));
			}
			if (!OrigMeshes.IsEmpty())
			{
				Out += FString::Printf(TEXT("    FModel Meshes: %s\n"), *FString::Join(OrigMeshes, TEXT(" | ")));
			}
		}
		else
		{
			Out += FString::Printf(TEXT("    FModel: (no json at %s)\n"), *NsJsonPath);
		}
		return Out;
	}
}

FString UROPAnimNotifyEditorLibrary::InspectMontageFxFull(const FString& MontagePath, const FString& FModelContentRoot)
{
	using namespace ROPMontageInspect;
	const double T0 = FPlatformTime::Seconds();

	FString CleanPkg = MontagePath.TrimStartAndEnd();
	int32 DotIdx = INDEX_NONE;
	int32 SlashIdx = INDEX_NONE;
	CleanPkg.FindLastChar(TEXT('.'), DotIdx);
	CleanPkg.FindLastChar(TEXT('/'), SlashIdx);
	if (DotIdx != INDEX_NONE && DotIdx > SlashIdx)
	{
		CleanPkg = CleanPkg.Left(DotIdx);
	}
	const FString AssetName = FPaths::GetBaseFilename(CleanPkg);
	const FString ObjPath = CleanPkg + TEXT(".") + AssetName;

	UAnimSequenceBase* Anim = LoadObject<UAnimSequenceBase>(nullptr, *ObjPath);
	if (!Anim)
	{
		return FString::Printf(TEXT("ERROR: Could not load UAnimSequenceBase at %s"), *ObjPath);
	}

	FString Report;
	Report += FString::Printf(TEXT("=== InspectMontageFxFull: %s (Length=%.4fs) ===\n"), *CleanPkg, Anim->GetPlayLength());

	if (const UAnimMontage* MT = Cast<UAnimMontage>(Anim))
	{
		for (const FSlotAnimationTrack& Slot : MT->SlotAnimTracks)
		{
			TArray<FString> Segs;
			for (const FAnimSegment& Seg : Slot.AnimTrack.AnimSegments)
			{
				Segs.Add(FString::Printf(TEXT("%s [%.3fs..%.3fs rate=%.2f]"),
					Seg.GetAnimReference() ? *Seg.GetAnimReference()->GetName() : TEXT("None"),
					Seg.StartPos, Seg.StartPos + Seg.GetLength(), Seg.AnimPlayRate));
			}
			Report += FString::Printf(TEXT("Slot '%s': %s\n"), *Slot.SlotName.ToString(), *FString::Join(Segs, TEXT(", ")));
		}
	}

	Report += TEXT("\n--- 1. Current UE Notifies ---\n");
	Report += DescribeNotifies(Anim);

	// Collect Niagara systems already referenced on UE montage
	TArray<FString> ReferencedNiagaraPkgs;
	for (const FAnimNotifyEvent& E : Anim->Notifies)
	{
		const UObject* NO = E.Notify ? static_cast<const UObject*>(E.Notify) : static_cast<const UObject*>(E.NotifyStateClass);
		if (!NO) continue;
		if (const FObjectPropertyBase* TP = CastField<FObjectPropertyBase>(NO->GetClass()->FindPropertyByName(TEXT("Template"))))
		{
			if (const UObject* TVal = TP->GetObjectPropertyValue_InContainer(NO))
			{
				ReferencedNiagaraPkgs.AddUnique(TVal->GetOutermost()->GetName());
			}
		}
	}

	// Parse FModel Montage JSON
	const FString FModelJsonPath = PkgToFModelJson(CleanPkg, FModelContentRoot);
	Report += FString::Printf(TEXT("\n--- 2. FModel Original FX/Gameplay Notifies (%s) ---\n"), *FModelJsonPath);

	FString JsonText;
	TArray<TSharedPtr<FJsonValue>> Root;
	if (!FFileHelper::LoadFileToString(JsonText, *FModelJsonPath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText), Root))
	{
		Report += TEXT("  (FModel JSON not found or unreadable)\n");
	}
	else
	{
		TMap<FString, TSharedPtr<FJsonObject>> ByName;
		TSharedPtr<FJsonObject> Main;
		for (const TSharedPtr<FJsonValue>& V : Root)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			if (!O.IsValid()) continue;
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
		if (Main.IsValid() && Main->TryGetObjectField(TEXT("Properties"), PP))
		{
			TArray<FString> TrackNames;
			const TArray<TSharedPtr<FJsonValue>>* TA = nullptr;
			if ((*PP)->TryGetArrayField(TEXT("AnimNotifyTracks"), TA))
			{
				for (const TSharedPtr<FJsonValue>& TV : *TA)
				{
					FString TN;
					TV->AsObject()->TryGetStringField(TEXT("TrackName"), TN);
					TrackNames.Add(TN);
				}
			}

			const TArray<TSharedPtr<FJsonValue>>* NA = nullptr;
			if ((*PP)->TryGetArrayField(TEXT("Notifies"), NA))
			{
				for (const TSharedPtr<FJsonValue>& NV : *NA)
				{
					const TSharedPtr<FJsonObject> NO = NV->AsObject();
					const TSharedPtr<FJsonObject>* Ref = nullptr;
					if (!NO->TryGetObjectField(TEXT("Notify"), Ref) || JTypeOfRef(*Ref).IsEmpty())
					{
						if (!NO->TryGetObjectField(TEXT("NotifyStateClass"), Ref))
						{
							continue;
						}
					}
					const FString NType = JTypeOfRef(*Ref);
					// Filter to FX, Trail, Ground, Projectile, MaterialVarying, PlayRate
					const bool bRelevant = NType.Contains(TEXT("Niagara")) || NType.Contains(TEXT("GroundSkillFx")) ||
						NType.Contains(TEXT("Trail")) || NType.Contains(TEXT("Projectile")) ||
						NType.Contains(TEXT("Material")) || NType.Contains(TEXT("PlayRate"));
					if (!bRelevant)
					{
						continue;
					}

					const int32 TrackIdx = static_cast<int32>(JNum(NO, TEXT("TrackIndex")));
					const FString TName = TrackNames.IsValidIndex(TrackIdx) ? TrackNames[TrackIdx] : TEXT("?");
					const double T = JNum(NO, TEXT("LinkValue"));
					const double D = JNum(NO, TEXT("Duration"));

					FString Detail;
					if (const TSharedPtr<FJsonObject>* Exp = ByName.Find(JShortRef(*Ref)))
					{
						const TSharedPtr<FJsonObject>* EP = nullptr;
						if ((*Exp)->TryGetObjectField(TEXT("Properties"), EP))
						{
							const TSharedPtr<FJsonObject> Pr = *EP;
							bool bEnabled = true;
							if (Pr->TryGetBoolField(TEXT("Enabled"), bEnabled) && !bEnabled)
							{
								Detail += TEXT(" [DISABLED]");
							}
							FString Sock;
							if (Pr->TryGetStringField(TEXT("SocketName"), Sock) && Sock != TEXT("None"))
							{
								Detail += TEXT(" @") + Sock;
							}
							bool bAtt = true;
							if ((Pr->TryGetBoolField(TEXT("Attached"), bAtt) || Pr->TryGetBoolField(TEXT("bAttached"), bAtt)) && !bAtt)
							{
								Detail += TEXT(" (World/Detached)");
							}
							const TSharedPtr<FJsonObject>* TRef = nullptr;
							if (Pr->TryGetObjectField(TEXT("Template"), TRef) || Pr->TryGetObjectField(TEXT("PSTemplate"), TRef))
							{
								FString FirstSock, SecondSock;
								if (Pr->TryGetStringField(TEXT("FirstSocketName"), FirstSock) && !FirstSock.IsEmpty())
								{
									Pr->TryGetStringField(TEXT("SecondSocketName"), SecondSock);
									Detail += TEXT(" @") + FirstSock + (SecondSock.IsEmpty() ? TEXT("") : (TEXT("~") + SecondSock));
								}
								const FString Pkg = JGamePkgOf(*TRef);
								if (!Pkg.IsEmpty())
								{
									ReferencedNiagaraPkgs.AddUnique(Pkg);
									Detail += TEXT(" -> ") + FPaths::GetBaseFilename(Pkg);
								}
							}
							const TArray<TSharedPtr<FJsonValue>>* FXList = nullptr;
							if (Pr->TryGetArrayField(TEXT("FXList"), FXList))
							{
								for (const TSharedPtr<FJsonValue>& FV : *FXList)
								{
									const TSharedPtr<FJsonObject>* SRef = nullptr;
									if (FV->AsObject().IsValid() && FV->AsObject()->TryGetObjectField(TEXT("Niagara"), SRef))
									{
										const FString Pkg = JGamePkgOf(*SRef);
										if (!Pkg.IsEmpty())
										{
											ReferencedNiagaraPkgs.AddUnique(Pkg);
											Detail += TEXT(" -> ") + FPaths::GetBaseFilename(Pkg);
										}
									}
								}
							}
							const TArray<TSharedPtr<FJsonValue>>* TList = nullptr;
							if (Pr->TryGetArrayField(TEXT("TrailList"), TList))
							{
								for (const TSharedPtr<FJsonValue>& TV : *TList)
								{
									const TSharedPtr<FJsonObject>* SRef = nullptr;
									if (TV->AsObject().IsValid() && TV->AsObject()->TryGetObjectField(TEXT("Value"), SRef))
									{
										const FString Pkg = JGamePkgOf(*SRef);
										if (!Pkg.IsEmpty())
										{
											ReferencedNiagaraPkgs.AddUnique(Pkg);
											Detail += TEXT(" -> ") + FPaths::GetBaseFilename(Pkg);
										}
									}
								}
							}
							// Projectile CodeName extraction
							FString ProjCode;
							if (Pr->TryGetStringField(TEXT("ProjectileCodeName"), ProjCode) || Pr->TryGetStringField(TEXT("ProjectileID"), ProjCode) || Pr->TryGetStringField(TEXT("CodeName"), ProjCode))
							{
								Detail += TEXT(" Code=") + ProjCode;
								MapKnownProjectileFx(ProjCode, ReferencedNiagaraPkgs);
							}
							const TArray<TSharedPtr<FJsonValue>>* InfoList = nullptr;
							if (Pr->TryGetArrayField(TEXT("ProjectileInfoList"), InfoList) || Pr->TryGetArrayField(TEXT("SpawnProjectileList"), InfoList))
							{
								for (const TSharedPtr<FJsonValue>& IV : *InfoList)
								{
									FString SubCode;
									if (IV->AsObject().IsValid() && (IV->AsObject()->TryGetStringField(TEXT("ProjectileCodeName"), SubCode) || IV->AsObject()->TryGetStringField(TEXT("CodeName"), SubCode)))
									{
										Detail += TEXT(" Code=") + SubCode;
										MapKnownProjectileFx(SubCode, ReferencedNiagaraPkgs);
									}
								}
							}
							double PlayRate = 0.0;
							if (Pr->TryGetNumberField(TEXT("PlayRate"), PlayRate) || Pr->TryGetNumberField(TEXT("TargetPlayRate"), PlayRate))
							{
								Detail += FString::Printf(TEXT(" rate=%.2f"), PlayRate);
							}
						}
					}

					Report += FString::Printf(TEXT("  t=%.4fs dur=%.4fs track=%d(%s) %s%s\n"), T, D, TrackIdx, *TName, *NType, *Detail);
				}
			}
		}
	}

	// Summarize every referenced NiagaraSystem (UE vs FModel) + collect StaticMeshes
	TArray<FString> ReferencedMeshPkgs;
	Report += FString::Printf(TEXT("\n--- 3. Referenced Niagara Systems (%d) ---\n"), ReferencedNiagaraPkgs.Num());
	for (const FString& SysPkg : ReferencedNiagaraPkgs)
	{
		Report += SummarizeNiagaraSystem(SysPkg, FModelContentRoot, ReferencedMeshPkgs);
	}

	// Summarize every referenced StaticMesh with exact bounding box dimensions
	Report += FString::Printf(TEXT("\n--- 4. Referenced FX StaticMeshes (%d) ---\n"), ReferencedMeshPkgs.Num());
	for (const FString& MeshPkg : ReferencedMeshPkgs)
	{
		const FString MName = FPaths::GetBaseFilename(MeshPkg);
		const FString MObjPath = MeshPkg + TEXT(".") + MName;
		UStaticMesh* SM = LoadObject<UStaticMesh>(nullptr, *MObjPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!SM)
		{
			// Also try resolving by short name across /Game in case it lives in /09_Resource/Mesh/
			const FString AltPath = UROPNiagaraEditorLibrary::ResolveAssetPath(MName, TEXT("StaticMesh"));
			if (!AltPath.IsEmpty())
			{
				SM = LoadObject<UStaticMesh>(nullptr, *AltPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
			}
		}
		if (SM)
		{
			const FBoxSphereBounds B = SM->GetBounds();
			const FVector SizeCm = B.BoxExtent * 2.0;
			Report += FString::Printf(TEXT("  [EXISTS] %s (%s) -> Size=(%.1f x %.1f x %.1f cm) Origin=(%.1f, %.1f, %.1f)\n"),
				*MName, *SM->GetOutermost()->GetName(), SizeCm.X, SizeCm.Y, SizeCm.Z, B.Origin.X, B.Origin.Y, B.Origin.Z);
		}
		else
		{
			Report += FString::Printf(TEXT("  [MISSING_IN_UE] %s (expected %s)\n"), *MName, *MeshPkg);
		}
	}

	const int32 ElapsedMs = FMath::RoundToInt((FPlatformTime::Seconds() - T0) * 1000.0);
	Report += FString::Printf(TEXT("\n[Completed in %d ms]\n"), ElapsedMs);
	return Report;
}
