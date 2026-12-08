#include "ROPMaterialEditorLibrary.h"

#include "MaterialEditingLibrary.h"
#include "Engine/Texture.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpression.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureSampleParameter.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"

FString UROPMaterialEditorLibrary::SetMaterialParameterDefaults(UMaterial* Material, const TMap<FName, float>& Scalars, const TMap<FName, FLinearColor>& Vectors)
{
	if (!Material)
	{
		return TEXT("no material");
	}
	TSet<FName> Done;
	FString Report;
	Material->Modify();
	for (UMaterialExpression* E : Material->GetExpressions())
	{
		if (UMaterialExpressionScalarParameter* S = Cast<UMaterialExpressionScalarParameter>(E))
		{
			if (const float* V = Scalars.Find(S->ParameterName))
			{
				S->Modify();
				Report += FString::Printf(TEXT("%s: %g -> %g\n"), *S->ParameterName.ToString(), S->DefaultValue, *V);
				S->DefaultValue = *V;
				Done.Add(S->ParameterName);
			}
		}
		else if (UMaterialExpressionVectorParameter* P = Cast<UMaterialExpressionVectorParameter>(E))
		{
			if (const FLinearColor* V = Vectors.Find(P->ParameterName))
			{
				P->Modify();
				Report += FString::Printf(TEXT("%s: %s -> %s\n"), *P->ParameterName.ToString(), *P->DefaultValue.ToString(), *V->ToString());
				P->DefaultValue = *V;
				Done.Add(P->ParameterName);
			}
		}
	}
	for (const TPair<FName, float>& It : Scalars)
	{
		if (!Done.Contains(It.Key))
		{
			Report += FString::Printf(TEXT("NOT FOUND scalar %s\n"), *It.Key.ToString());
		}
	}
	for (const TPair<FName, FLinearColor>& It : Vectors)
	{
		if (!Done.Contains(It.Key))
		{
			Report += FString::Printf(TEXT("NOT FOUND vector %s\n"), *It.Key.ToString());
		}
	}
	if (Done.Num() > 0)
	{
		UMaterialEditingLibrary::RecompileMaterial(Material);
		Material->MarkPackageDirty();
	}
	return Report;
}

FString UROPMaterialEditorLibrary::DescribeMaterialParameters(UMaterial* Material)
{
	if (!Material)
	{
		return TEXT("no material");
	}
	FString Report;
	for (UMaterialExpression* E : Material->GetExpressions())
	{
		if (const UMaterialExpressionScalarParameter* S = Cast<UMaterialExpressionScalarParameter>(E))
		{
			Report += FString::Printf(TEXT("%s = %g\n"), *S->ParameterName.ToString(), S->DefaultValue);
		}
		else if (const UMaterialExpressionVectorParameter* P = Cast<UMaterialExpressionVectorParameter>(E))
		{
			Report += FString::Printf(TEXT("%s = %s\n"), *P->ParameterName.ToString(), *P->DefaultValue.ToString());
		}
		else if (const UMaterialExpressionTextureSampleParameter* T = Cast<UMaterialExpressionTextureSampleParameter>(E))
		{
			Report += FString::Printf(TEXT("%s = %s\n"), *T->ParameterName.ToString(), T->Texture ? *T->Texture->GetPathName() : TEXT("None"));
		}
	}
	return Report.IsEmpty() ? TEXT("no parameters") : Report;
}

int32 UROPMaterialEditorLibrary::ClearMaterialExpressions(UMaterial* Material)
{
	if (!Material)
	{
		return 0;
	}
	// copy first: DeleteMaterialExpression removes from the collection being iterated
	TArray<UMaterialExpression*> All;
	for (UMaterialExpression* E : Material->GetExpressions())
	{
		if (E)
		{
			All.Add(E);
		}
	}
	for (UMaterialExpression* E : All)
	{
		UMaterialEditingLibrary::DeleteMaterialExpression(Material, E);
	}
	Material->MarkPackageDirty();
	return All.Num();
}

bool UROPMaterialEditorLibrary::ConnectExpressionOutputByIndex(UMaterialExpression* From, int32 FromOutputIndex, UMaterialExpression* To, FName ToInputName)
{
	if (!From || !To || FromOutputIndex < 0 || FromOutputIndex >= From->GetOutputs().Num())
	{
		return false;
	}
	for (FExpressionInputIterator It{ To }; It; ++It)
	{
		if (ToInputName.IsNone() || To->GetInputName(It.Index) == ToInputName)
		{
			To->Modify();
			It->Connect(FromOutputIndex, From);
			return true;
		}
	}
	return false;
}

bool UROPMaterialEditorLibrary::ConnectExpressionOutputToProperty(UMaterial* Material, UMaterialExpression* From, int32 FromOutputIndex, EMaterialProperty Property)
{
	if (!Material || !From || FromOutputIndex < 0 || FromOutputIndex >= From->GetOutputs().Num())
	{
		return false;
	}
	FExpressionInput* Input = Material->GetExpressionInputForProperty(Property);
	if (!Input)
	{
		return false;
	}
	Material->Modify();
	Input->Connect(FromOutputIndex, From);
	return true;
}
