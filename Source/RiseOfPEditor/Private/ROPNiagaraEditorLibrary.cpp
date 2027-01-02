#include "ROPNiagaraEditorLibrary.h"

#include "NiagaraEmitter.h"
#include "NiagaraEmitterBase.h"
#include "NiagaraEmitterHandle.h"
#include "NiagaraRendererProperties.h"
#include "NiagaraRibbonRendererProperties.h"
#include "NiagaraSystem.h"
#include "NiagaraComponent.h"
#include "NiagaraDataSet.h"
#include "NiagaraEmitterInstance.h"
#include "NiagaraSystemInstance.h"
#include "NiagaraSystemInstanceController.h"
#include "Misc/FileHelper.h"

namespace
{
	const FNiagaraEmitterHandle* FindHandle(UNiagaraSystem* System, FName EmitterName)
	{
		if (!System)
		{
			return nullptr;
		}
		for (const FNiagaraEmitterHandle& Handle : System->GetEmitterHandles())
		{
			if (Handle.GetName() == EmitterName)
			{
				return &Handle;
			}
		}
		return nullptr;
	}

	// UNiagaraRibbonRendererProperties is MinimalAPI; compare the class name instead of relying on more exports than StaticClass.
	TArray<UNiagaraRibbonRendererProperties*> RibbonRenderers(const FNiagaraEmitterHandle& Handle)
	{
		TArray<UNiagaraRibbonRendererProperties*> Out;
		if (FVersionedNiagaraEmitterData* Data = Handle.GetEmitterData())
		{
			for (UNiagaraRendererProperties* R : Data->GetRenderers())
			{
				if (R && R->GetClass()->GetFName() == TEXT("NiagaraRibbonRendererProperties"))
				{
					Out.Add(static_cast<UNiagaraRibbonRendererProperties*>(R));
				}
			}
		}
		return Out;
	}

	// RootName is a protected UPROPERTY (GetRootVariable() is private) -> read it through reflection
	FName RootNameOf(const FNiagaraVariableAttributeBinding& B)
	{
		const FNameProperty* P = CastField<FNameProperty>(FNiagaraVariableAttributeBinding::StaticStruct()->FindPropertyByName(TEXT("RootName")));
		return P ? P->GetPropertyValue_InContainer(&B) : NAME_None;
	}

	FString Describe(const TCHAR* Label, const FNiagaraVariableAttributeBinding& B)
	{
		const FNiagaraVariableBase& Var = B.GetParamMapBindableVariable();
		return FString::Printf(TEXT("%s=%s (%s) root=%s dataset=%s found=%d"), Label, *Var.GetName().ToString(),
			*Var.GetType().GetName(), *RootNameOf(B).ToString(), *B.GetDataSetBindableVariable().GetName().ToString(),
			B.DoesBindingExistOnSource() ? 1 : 0);
	}
}

FString UROPNiagaraEditorLibrary::DescribeRibbonBindings(UNiagaraSystem* System, FName EmitterName)
{
	const FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName);
	if (!Handle)
	{
		return FString::Printf(TEXT("emitter %s not found"), *EmitterName.ToString());
	}
	FString Report;
	for (UNiagaraRibbonRendererProperties* R : RibbonRenderers(*Handle))
	{
		Report += FString::Printf(TEXT("%s: %s | %s\n"), *R->GetName(), *Describe(TEXT("RibbonId"), R->RibbonIdBinding),
			*Describe(TEXT("LinkOrder"), R->RibbonLinkOrderBinding));
	}
	return Report.IsEmpty() ? TEXT("no ribbon renderer") : Report;
}

FString UROPNiagaraEditorLibrary::SetRibbonIdBinding(UNiagaraSystem* System, FName EmitterName, FName AttributeName, bool bInt32)
{
	const FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName);
	if (!Handle)
	{
		return FString::Printf(TEXT("emitter %s not found"), *EmitterName.ToString());
	}
	const FVersionedNiagaraEmitterBase Versioned = Handle->GetInstance().ToBase();  // FVersionedNiagaraEmitter overload is deprecated (5.7)
	FProperty* Prop = UNiagaraRibbonRendererProperties::StaticClass()->FindPropertyByName(TEXT("RibbonIdBinding"));
	TArray<UNiagaraRibbonRendererProperties*> Renderers = RibbonRenderers(*Handle);
	for (UNiagaraRibbonRendererProperties* R : Renderers)
	{
		R->Modify();
		R->PreEditChange(Prop);
		// SetValue keeps the binding's current type (default NiagaraID) and then fails to find an int attribute, so set
		// the type first with Setup (it calls SetValue without an emitter = no existence check), then resolve it
		// against the real emitter with SetValue.
		const FNiagaraVariableBase Root(bInt32 ? FNiagaraTypeDefinition::GetIntDef() : FNiagaraTypeDefinition::GetIDDef(), AttributeName);
		R->RibbonIdBinding.Setup(Root, FNiagaraVariable(Root), R->GetCurrentSourceMode());
		R->RibbonIdBinding.SetValue(AttributeName, Versioned, R->GetCurrentSourceMode());
		FPropertyChangedEvent Event(Prop, EPropertyChangeType::ValueSet);
		R->PostEditChangeProperty(Event);
	}
	System->RequestCompile(false);
	System->WaitForCompilationComplete(false, false);
	System->MarkPackageDirty();
	return FString::Printf(TEXT("set %d renderer(s) to %s\n"), Renderers.Num(), *AttributeName.ToString()) + DescribeRibbonBindings(System, EmitterName);
}

FString UROPNiagaraEditorLibrary::DumpParticleData(UNiagaraComponent* Component, FName EmitterName, const FString& CsvPath)
{
	if (!Component)
	{
		return TEXT("no component");
	}
	FNiagaraSystemInstanceControllerConstPtr Controller = Component->GetSystemInstanceController();
	const FNiagaraSystemInstance* Instance = Controller.IsValid() ? Controller->GetSystemInstance_Unsafe() : nullptr;
	if (!Instance)
	{
		return TEXT("no live system instance (run it in Simulate/PIE)");
	}
	for (const FNiagaraEmitterInstanceRef& Emitter : Instance->GetEmitters())
	{
		if (Emitter->GetEmitterHandle().GetName() != EmitterName)
		{
			continue;
		}
		const FNiagaraDataSet& DataSet = Emitter->GetParticleData();
		if (DataSet.GetSimTarget() != ENiagaraSimTarget::CPUSim)
		{
			return TEXT("GPU emitter - data not readable on the game thread");
		}
		const FNiagaraDataBuffer* Buffer = DataSet.GetCurrentData();
		if (!Buffer)
		{
			return TEXT("no current data");
		}
		const TArray<FNiagaraVariableBase>& Vars = DataSet.GetVariables();
		const TArray<FNiagaraVariableLayoutInfo>& Layouts = DataSet.GetVariableLayouts();
		static const TCHAR* Suffix[] = { TEXT(".x"), TEXT(".y"), TEXT(".z"), TEXT(".w") };

		// column = (kind 0 float / 1 int32 / 2 half, component index)
		TArray<TPair<int32, uint32>> Cols;
		FString Csv = TEXT("i");
		for (int32 V = 0; V < Vars.Num() && V < Layouts.Num(); ++V)
		{
			const FNiagaraVariableLayoutInfo& L = Layouts[V];
			const FString Base = Vars[V].GetName().ToString();
			auto Add = [&](int32 Kind, uint32 Start, uint32 Num)
			{
				for (uint32 C = 0; C < Num; ++C)
				{
					Cols.Add(TPair<int32, uint32>(Kind, Start + C));
					Csv += TEXT(",") + Base;
					if (Num > 1)
					{
						Csv += C < 4 ? FString(Suffix[C]) : FString::Printf(TEXT(".%u"), C);
					}
				}
			};
			Add(0, L.GetFloatComponentStart(), L.GetNumFloatComponents());
			Add(1, L.GetInt32ComponentStart(), L.GetNumInt32Components());
			Add(2, L.GetHalfComponentStart(), L.GetNumHalfComponents());
		}
		Csv += TEXT("\n");
		const uint32 Num = Buffer->GetNumInstances();
		for (uint32 I = 0; I < Num; ++I)
		{
			Csv += FString::FromInt(I);
			for (const TPair<int32, uint32>& Col : Cols)
			{
				if (Col.Key == 0)
				{
					Csv += FString::Printf(TEXT(",%.4f"), *Buffer->GetInstancePtrFloat(Col.Value, I));
				}
				else if (Col.Key == 1)
				{
					Csv += FString::Printf(TEXT(",%d"), *Buffer->GetInstancePtrInt32(Col.Value, I));
				}
				else
				{
					Csv += FString::Printf(TEXT(",%.4f"), static_cast<float>(*Buffer->GetInstancePtrHalf(Col.Value, I)));
				}
			}
			Csv += TEXT("\n");
		}
		FFileHelper::SaveStringToFile(Csv, *CsvPath);
		return FString::Printf(TEXT("%s: %u particles, %d columns -> %s"), *EmitterName.ToString(), Num, Cols.Num(), *CsvPath);
	}
	return FString::Printf(TEXT("emitter %s not running"), *EmitterName.ToString());
}

namespace
{
	FName UserName(const FString& Name)
	{
		return FName(Name.StartsWith(TEXT("User.")) ? Name : TEXT("User.") + Name);
	}
}

FString UROPNiagaraEditorLibrary::SetUserParameters(UNiagaraSystem* System, const TMap<FString, float>& Floats, const TMap<FString, FLinearColor>& Colors)
{
	if (!System)
	{
		return TEXT("no system");
	}
	FNiagaraUserRedirectionParameterStore& Store = System->GetExposedParameters();
	System->Modify();
	FString Report;
	int32 Changed = 0;
	for (const TPair<FString, float>& It : Floats)
	{
		const FNiagaraVariable Var(FNiagaraTypeDefinition::GetFloatDef(), UserName(It.Key));
		if (Store.IndexOf(Var) == INDEX_NONE)
		{
			Report += FString::Printf(TEXT("NOT FOUND float %s\n"), *Var.GetName().ToString());
			continue;
		}
		const float Old = Store.GetParameterValue<float>(Var);
		Store.SetParameterValue(It.Value, Var, false);
		Report += FString::Printf(TEXT("%s: %g -> %g\n"), *Var.GetName().ToString(), Old, It.Value);
		++Changed;
	}
	for (const TPair<FString, FLinearColor>& It : Colors)
	{
		const FNiagaraVariable Var(FNiagaraTypeDefinition::GetColorDef(), UserName(It.Key));
		if (Store.IndexOf(Var) == INDEX_NONE)
		{
			Report += FString::Printf(TEXT("NOT FOUND color %s\n"), *Var.GetName().ToString());
			continue;
		}
		const FLinearColor Old = Store.GetParameterValue<FLinearColor>(Var);
		Store.SetParameterValue(It.Value, Var, false);
		Report += FString::Printf(TEXT("%s: %s -> %s\n"), *Var.GetName().ToString(), *Old.ToString(), *It.Value.ToString());
		++Changed;
	}
	if (Changed > 0)
	{
		System->MarkPackageDirty();
	}
	return Report;
}

FString UROPNiagaraEditorLibrary::DescribeUserParameters(UNiagaraSystem* System)
{
	if (!System)
	{
		return TEXT("no system");
	}
	const FNiagaraUserRedirectionParameterStore& Store = System->GetExposedParameters();
	FString Report;
	for (const FNiagaraVariableWithOffset& V : Store.ReadParameterVariables())
	{
		const FNiagaraTypeDefinition& T = V.GetType();
		FString Value;
		if (T == FNiagaraTypeDefinition::GetFloatDef())
		{
			Value = FString::Printf(TEXT("%g"), Store.GetParameterValue<float>(V));
		}
		else if (T == FNiagaraTypeDefinition::GetIntDef())
		{
			Value = FString::FromInt(Store.GetParameterValue<int32>(V));
		}
		else if (T == FNiagaraTypeDefinition::GetBoolDef())
		{
			Value = Store.GetParameterValue<FNiagaraBool>(V).GetValue() ? TEXT("true") : TEXT("false");
		}
		else if (T == FNiagaraTypeDefinition::GetVec3Def() || T == FNiagaraTypeDefinition::GetPositionDef())
		{
			Value = Store.GetParameterValue<FVector3f>(V).ToString();
		}
		else if (T == FNiagaraTypeDefinition::GetColorDef())
		{
			Value = Store.GetParameterValue<FLinearColor>(V).ToString();
		}
		else
		{
			Value = TEXT("(not shown)");
		}
		Report += FString::Printf(TEXT("%s (%s) = %s\n"), *V.GetName().ToString(), *T.GetName(), *Value);
	}
	return Report.IsEmpty() ? TEXT("no user parameters") : Report;
}

FString UROPNiagaraEditorLibrary::SetEmitterGpuFixedBounds(UNiagaraSystem* System, FName EmitterName, FVector BoundsMin, FVector BoundsMax)
{
	const FNiagaraEmitterHandle* Handle = FindHandle(System, EmitterName);
	FVersionedNiagaraEmitterData* Data = Handle != nullptr ? Handle->GetEmitterData() : nullptr;
	UNiagaraEmitter* Emitter = Handle != nullptr ? Handle->GetInstance().Emitter.Get() : nullptr;
	if (Data == nullptr || Emitter == nullptr)
	{
		return FString::Printf(TEXT("emitter %s not found"), *EmitterName.ToString());
	}
	Emitter->Modify();
	Data->SimTarget = ENiagaraSimTarget::GPUComputeSim;
	Data->CalculateBoundsMode = ENiagaraEmitterCalculateBoundMode::Fixed;
	Data->FixedBounds = FBox(BoundsMin, BoundsMax);
	FPropertyChangedEvent Event(FVersionedNiagaraEmitterData::StaticStruct()->FindPropertyByName(GET_MEMBER_NAME_CHECKED(FVersionedNiagaraEmitterData, SimTarget)), EPropertyChangeType::ValueSet);
	Emitter->PostEditChangeVersionedProperty(Event, Handle->GetInstance().Version);
	System->RequestCompile(true);
	System->WaitForCompilationComplete(true, false);
	System->MarkPackageDirty();
	return FString::Printf(TEXT("%s: GPU, fixed bounds %s .. %s"), *EmitterName.ToString(), *BoundsMin.ToString(), *BoundsMax.ToString());
}
