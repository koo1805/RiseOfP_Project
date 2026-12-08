// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotify_PlayNiagaraEffect.h"
#include "Animation/Defines/ROPNiagaraNotifyTypes.h"

#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Actor.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>

namespace ROPNiagaraNotify
{
    void ApplyVariables(UFXSystemComponent* Component, const TMap<FName, float>& Floats, const TMap<FName, FVector>& Vectors)
    {
        if (!Component)
        {
            return;
        }
        for (const TPair<FName, float>& It : Floats)
        {
            Component->SetFloatParameter(It.Key, It.Value);
        }
        for (const TPair<FName, FVector>& It : Vectors)
        {
            Component->SetVectorParameter(It.Key, It.Value);
        }
    }

    static bool IsAnyWeaponBroken(const AActor* Owner, const TArray<FName>& Names)
    {
        if (!Owner)
        {
            return false;
        }
        for (const FName& Name : Names)
        {
            // 목록 이름은 "E_R" 또는 "ELWeaponAttachPointType::E_R" 형태일 수 있다 → 마지막 "::" 뒤만 쓴다
            FString Short = Name.ToString();
            int32 Idx = INDEX_NONE;
            if (Short.FindLastChar(TEXT(':'), Idx))
            {
                Short = Short.Mid(Idx + 1);
            }
            if (Owner->ActorHasTag(FName(*(TEXT("ROPWeaponBroken_") + Short))))
            {
                return true;
            }
        }
        return false;
    }

    bool PassesWeaponBrokenCondition(const USkeletalMeshComponent* MeshComp, const TArray<FName>& EnableWhenBroken, const TArray<FName>& DisableWhenBroken)
    {
        if (EnableWhenBroken.Num() == 0 && DisableWhenBroken.Num() == 0)
        {
            return true;
        }
        const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
        if (EnableWhenBroken.Num() > 0 && !IsAnyWeaponBroken(Owner, EnableWhenBroken))
        {
            return false;
        }
        if (DisableWhenBroken.Num() > 0 && IsAnyWeaponBroken(Owner, DisableWhenBroken))
        {
            return false;
        }
        return true;
    }
}

FString UROPAnimNotify_PlayNiagaraEffect::GetNotifyName_Implementation() const
{
    return Template ? Template->GetName() + TEXT(" (ROP)") : TEXT("Play Niagara Effect (ROP)");
}

void UROPAnimNotify_PlayNiagaraEffect::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    if (!bEnabled || !ROPNiagaraNotify::PassesWeaponBrokenCondition(MeshComp, EnableWhenWeaponInListBroken, DisableWhenWeaponInListBroken))
    {
        return;
    }
    Super::Notify(MeshComp, Animation, EventReference);
}

UFXSystemComponent* UROPAnimNotify_PlayNiagaraEffect::SpawnEffect(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation)
{
    // 엔진 SpawnEffect와 같되, 자동 활성화를 끄고 User 파라미터를 넣은 뒤 활성화한다
    if (!Template || !MeshComp || Template->IsLooping())
    {
        return nullptr;
    }
    UNiagaraComponent* Comp = nullptr;
    const FTransform SocketTransform = MeshComp->GetSocketTransform(SocketName);
    if (Attached)
    {
        Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(Template, MeshComp, SocketName, LocationOffset, RotationOffset,
            EAttachLocation::KeepRelativeOffset, true, false);
        if (Comp && bUseAbsoluteRotation)
        {
            Comp->SetUsingAbsoluteRotation(true);
            Comp->SetWorldRotation(RotationOffset);
        }
    }
    else
    {
        const FQuat Rot = bUseAbsoluteRotation ? RotationOffset.Quaternion() : SocketTransform.GetRotation() * RotationOffset.Quaternion();
        Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(MeshComp->GetWorld(), Template, SocketTransform.TransformPosition(LocationOffset),
            Rot.Rotator(), FVector(1.0f), true, false);
    }
    if (Comp)
    {
        Comp->SetUsingAbsoluteScale(bAbsoluteScale);
        Comp->SetRelativeScale3D_Direct(Scale);
        ROPNiagaraNotify::ApplyVariables(Comp, ApplyVariableFloat, ApplyVariableVector3);
        Comp->Activate(true);
    }
    return Comp;
}
