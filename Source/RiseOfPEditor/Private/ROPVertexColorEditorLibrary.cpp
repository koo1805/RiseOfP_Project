#include "ROPVertexColorEditorLibrary.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Rendering/ColorVertexBuffer.h"
#include "RenderResource.h"
#include "StaticMeshComponentLODInfo.h"
#include "StaticMeshResources.h"

DEFINE_LOG_CATEGORY_STATIC(LogROPVertexColor, Log, All);

namespace ROPVertexColor
{
	const FStaticMeshLODResources* GetLOD0(UStaticMeshComponent* Component)
	{
		if (!Component)
		{
			return nullptr;
		}
		const UStaticMesh* Mesh = Component->GetStaticMesh();
		if (!Mesh || !Mesh->GetRenderData() || Mesh->GetRenderData()->LODResources.Num() == 0)
		{
			return nullptr;
		}
		return &Mesh->GetRenderData()->LODResources[0];
	}

	// Same steps as MeshPaintHelpers::SetInstanceColorDataForLOD (editor Mesh Paint), LOD0 only.
	void Apply(UStaticMeshComponent* Component, const TArray<FColor>& Colors)
	{
		Component->Modify();
		Component->SetLODDataCount(1, Component->LODData.Num());
		FStaticMeshComponentLODInfo& LODInfo = Component->LODData[0];
		if (LODInfo.OverrideVertexColors)
		{
			LODInfo.ReleaseOverrideVertexColorsAndBlock();
		}
		LODInfo.OverrideVertexColors = new FColorVertexBuffer;
		LODInfo.OverrideVertexColors->InitFromColorArray(Colors);
		LODInfo.PaintedVertices.Empty();
		Component->CachePaintedDataIfNecessary();
		BeginInitResource(LODInfo.OverrideVertexColors);
		Component->MarkRenderStateDirty();
		Component->MarkPackageDirty();
	}
}

int32 UROPVertexColorEditorLibrary::SetVertexColorsByPosition(UStaticMeshComponent* Component, const TArray<FVector>& SourcePositions,
	const TArray<FColor>& SourceColors, float Tolerance, int32& OutUnmatched)
{
	OutUnmatched = 0;
	const FStaticMeshLODResources* LOD = ROPVertexColor::GetLOD0(Component);
	if (!LOD || SourcePositions.Num() == 0 || SourcePositions.Num() != SourceColors.Num())
	{
		UE_LOG(LogROPVertexColor, Warning, TEXT("SetVertexColorsByPosition: bad input on %s (src %d / %d)"),
			Component ? *Component->GetPathName() : TEXT("null"), SourcePositions.Num(), SourceColors.Num());
		return -1;
	}

	// uniform grid over the source positions
	const double Cell = FMath::Max<double>(Tolerance, 0.5);
	const double TolSq = double(Tolerance) * Tolerance;
	auto Key = [Cell](const FVector& P)
	{
		return FIntVector(FMath::FloorToInt(P.X / Cell), FMath::FloorToInt(P.Y / Cell), FMath::FloorToInt(P.Z / Cell));
	};
	TMap<FIntVector, TArray<int32>> Grid;
	Grid.Reserve(SourcePositions.Num());
	for (int32 i = 0; i < SourcePositions.Num(); ++i)
	{
		Grid.FindOrAdd(Key(SourcePositions[i])).Add(i);
	}

	const FPositionVertexBuffer& Positions = LOD->VertexBuffers.PositionVertexBuffer;
	const int32 NumVerts = Positions.GetNumVertices();
	TArray<FColor> Colors;
	Colors.Init(FColor::White, NumVerts);
	for (int32 v = 0; v < NumVerts; ++v)
	{
		const FVector P(Positions.VertexPosition(v));
		const FIntVector K = Key(P);
		int32 Best = INDEX_NONE;
		double BestSq = TolSq;
		for (int32 dx = -1; dx <= 1; ++dx)
		for (int32 dy = -1; dy <= 1; ++dy)
		for (int32 dz = -1; dz <= 1; ++dz)
		{
			if (const TArray<int32>* Bucket = Grid.Find(K + FIntVector(dx, dy, dz)))
			{
				for (int32 i : *Bucket)
				{
					const double D = FVector::DistSquared(P, SourcePositions[i]);
					if (D <= BestSq)
					{
						BestSq = D;
						Best = i;
					}
				}
			}
		}
		if (Best == INDEX_NONE)
		{
			++OutUnmatched;
		}
		else
		{
			Colors[v] = SourceColors[Best];
		}
	}

	ROPVertexColor::Apply(Component, Colors);
	return NumVerts - OutUnmatched;
}

bool UROPVertexColorEditorLibrary::SetVertexColorsDirect(UStaticMeshComponent* Component, const TArray<FColor>& Colors)
{
	const FStaticMeshLODResources* LOD = ROPVertexColor::GetLOD0(Component);
	if (!LOD || Colors.Num() != LOD->GetNumVertices())
	{
		UE_LOG(LogROPVertexColor, Warning, TEXT("SetVertexColorsDirect: count mismatch on %s (%d colors)"),
			Component ? *Component->GetPathName() : TEXT("null"), Colors.Num());
		return false;
	}
	ROPVertexColor::Apply(Component, Colors);
	return true;
}

bool UROPVertexColorEditorLibrary::ClearVertexColors(UStaticMeshComponent* Component)
{
	if (!Component)
	{
		return false;
	}
	Component->Modify();
	for (FStaticMeshComponentLODInfo& LODInfo : Component->LODData)
	{
		if (LODInfo.OverrideVertexColors)
		{
			LODInfo.ReleaseOverrideVertexColorsAndBlock();
		}
		LODInfo.PaintedVertices.Empty();
	}
	Component->bCustomOverrideVertexColorPerLOD = false;
	Component->MarkRenderStateDirty();
	Component->MarkPackageDirty();
	return true;
}

bool UROPVertexColorEditorLibrary::HasVertexColors(UStaticMeshComponent* Component)
{
	return Component && Component->LODData.Num() > 0 && Component->LODData[0].OverrideVertexColors != nullptr;
}

int32 UROPVertexColorEditorLibrary::GetLOD0VertexCount(UStaticMeshComponent* Component)
{
	const FStaticMeshLODResources* LOD = ROPVertexColor::GetLOD0(Component);
	return LOD ? LOD->GetNumVertices() : 0;
}
