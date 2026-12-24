// Fill out your copyright notice in the Description page of Project Settings.


#include "AbilitySystem/GameplayCue/ROPGameplayCueNotify_LoopingFx.h"
#include <NiagaraComponent.h>
#include <Particles/ParticleSystemComponent.h>

bool AROPGameplayCueNotify_LoopingFx::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
    /* 엔진이 Looping Effects를 켜고 LoopingSpawnResults에 결과를 담는다 */
    const bool bResult = Super::WhileActive_Implementation(Target, Parameters);

    ApplyLoopingNiagaraParameters();

    return bResult;
}

void AROPGameplayCueNotify_LoopingFx::ApplyLoopingNiagaraParameters()
{
    if (LoopingNiagaraFloatParameters.IsEmpty())
    {
        return;
    }

    for (const TObjectPtr<UFXSystemComponent>& FxComponent : LoopingSpawnResults.FxSystemComponents)
    {
        UNiagaraComponent* NiagaraComponent = Cast<UNiagaraComponent>(FxComponent.Get());
        if (!NiagaraComponent)
        {
            continue;
        }

        const FName AttachSocketName = NiagaraComponent->GetAttachSocketName();
        for (const FROPCueNiagaraFloatParameter& Parameter : LoopingNiagaraFloatParameters)
        {
            if (Parameter.ParameterName.IsNone())
            {
                continue;
            }

            if (Parameter.AttachSocketName.IsNone() || Parameter.AttachSocketName == AttachSocketName)
            {
                NiagaraComponent->SetVariableFloat(Parameter.ParameterName, Parameter.Value);
            }
        }
    }
}
