#include "ROPFoliageEditorLibrary.h"

#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "FoliageType_InstancedStaticMesh.h"
#include "InstancedFoliage.h"
#include "InstancedFoliageActor.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogROPFoliage, Log, All);

int32 UROPFoliageEditorLibrary::AddFoliageInstances(ULevel* Level, const FROPFoliageTypeSettings& Settings, const TArray<FTransform>& Transforms)
{
	if (!Level || !Settings.Mesh)
	{
		UE_LOG(LogROPFoliage, Warning, TEXT("AddFoliageInstances: level or mesh is null"));
		return 0;
	}

	AInstancedFoliageActor* IFA = AInstancedFoliageActor::GetInstancedFoliageActorForLevel(Level, /*bCreateIfNone*/ true);
	if (!IFA)
	{
		UE_LOG(LogROPFoliage, Warning, TEXT("AddFoliageInstances: no InstancedFoliageActor for %s"), *Level->GetOuter()->GetName());
		return 0;
	}

	// Local foliage type owned by the IFA (Outer == IFA -> AddFoliageType keeps it as its own entry, even when another
	// type already uses the same mesh).
	IFA->Modify();
	UFoliageType_InstancedStaticMesh* Type = NewObject<UFoliageType_InstancedStaticMesh>(IFA, NAME_None, RF_Transactional);
	Type->SetStaticMesh(Settings.Mesh);
	Type->OverrideMaterials.Reset();
	for (const TObjectPtr<UMaterialInterface>& Material : Settings.OverrideMaterials)
	{
		Type->OverrideMaterials.Add(Material);
	}
	Type->CullDistance.Min = Settings.CullStart;
	Type->CullDistance.Max = Settings.CullEnd;
	Type->CastShadow = Settings.bCastShadow;
	Type->bReceivesDecals = Settings.bReceivesDecals;
	if (Settings.LightMapResolution > 0)
	{
		Type->bOverrideLightMapRes = true;
		Type->OverriddenLightMapRes = Settings.LightMapResolution;
	}
	if (!Settings.CollisionProfile.IsNone() && Settings.CollisionProfile != FName(TEXT("Default")))
	{
		Type->BodyInstance.SetCollisionProfileName(Settings.CollisionProfile);
	}

	FFoliageInfo* Info = nullptr;
	UFoliageType* AddedType = IFA->AddFoliageType(Type, &Info);
	if (!AddedType || !Info)
	{
		UE_LOG(LogROPFoliage, Warning, TEXT("AddFoliageInstances: AddFoliageType failed for %s"), *Settings.Mesh->GetName());
		return 0;
	}

	TArray<FFoliageInstance> Instances;
	Instances.Reserve(Transforms.Num());
	for (const FTransform& Transform : Transforms)
	{
		const FVector Scale = Transform.GetScale3D();
		if (FMath::IsNearlyZero(Scale.X) || FMath::IsNearlyZero(Scale.Y) || FMath::IsNearlyZero(Scale.Z))
		{
			continue; // scaled to zero in the original (removed); a zero axis breaks the lighting build
		}
		FFoliageInstance& Instance = Instances.AddDefaulted_GetRef();
		Instance.SetInstanceWorldTransform(Transform);
	}

	TArray<const FFoliageInstance*> InstancePtrs;
	InstancePtrs.Reserve(Instances.Num());
	for (const FFoliageInstance& Instance : Instances)
	{
		InstancePtrs.Add(&Instance);
	}

	Info->AddInstances(AddedType, InstancePtrs);
	Info->Refresh(/*Async*/ false, /*Force*/ true);
	Level->MarkPackageDirty();
	return InstancePtrs.Num();
}

int32 UROPFoliageEditorLibrary::ClearLevelFoliage(ULevel* Level)
{
	if (!Level)
	{
		return 0;
	}
	AInstancedFoliageActor* IFA = AInstancedFoliageActor::GetInstancedFoliageActorForLevel(Level, /*bCreateIfNone*/ false);
	if (!IFA)
	{
		return 0;
	}

	TArray<UFoliageType*> Types;
	IFA->ForEachFoliageInfo([&Types](UFoliageType* FoliageType, FFoliageInfo&)
	{
		Types.Add(FoliageType);
		return true;
	});
	if (Types.Num() > 0)
	{
		IFA->Modify();
		IFA->RemoveFoliageType(Types.GetData(), Types.Num());
		Level->MarkPackageDirty();
	}
	return Types.Num();
}

int32 UROPFoliageEditorLibrary::GetLevelFoliageInstanceCount(ULevel* Level)
{
	if (!Level)
	{
		return 0;
	}
	AInstancedFoliageActor* IFA = AInstancedFoliageActor::GetInstancedFoliageActorForLevel(Level, /*bCreateIfNone*/ false);
	if (!IFA)
	{
		return 0;
	}

	int32 Count = 0;
	IFA->ForEachFoliageInfo([&Count](UFoliageType*, FFoliageInfo& Info)
	{
		Count += Info.Instances.Num();
		return true;
	});
	return Count;
}
