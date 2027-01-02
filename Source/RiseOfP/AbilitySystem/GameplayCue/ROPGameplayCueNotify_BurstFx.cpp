// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPGameplayCueNotify_BurstFx.h"
#include <Character/Components/ROPMaterialVaryingComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GameFramework/Character.h>

bool UROPGameplayCueNotify_BurstFx::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
    const bool bHandled = Super::OnExecute_Implementation(Target, Parameters);

    const ACharacter* Character = Cast<ACharacter>(Target);
    UROPMaterialVaryingComponent* MaterialVaryingComponent = UROPGameplayFunctionLibrary::GetMaterialVaryingComponent(Target);
    if (!MaterialVarying || !Character || !MaterialVaryingComponent)
    {
        return bHandled;
    }

    /* 구간이 없는 한 번짜리 연출 : 시작하자마자 구간을 끝내 커브를 끝까지 재생하고 스스로 끝나게 한다 */
    MaterialVaryingComponent->Play(0, this, MaterialVarying, Character->GetMesh(), MaterialVaryingTarget, false, false);
    MaterialVaryingComponent->Stop(0, this, false);

    return bHandled;
}
