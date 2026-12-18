// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotifyState_TimedNiagaraEffect.h"
#include <Animation/Defines/ROPNiagaraNotifyTypes.h>
#include <Animation/AnimSequenceBase.h>
#include <Components/MeshComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>

UROPAnimNotifyState_TimedNiagaraEffect::UROPAnimNotifyState_TimedNiagaraEffect(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
}

FString UROPAnimNotifyState_TimedNiagaraEffect::GetNotifyName_Implementation() const
{
    return Template ? Template->GetName() + TEXT(" (ROP)") : TEXT("Timed Niagara Effect (ROP)");
}

UFXSystemComponent* UROPAnimNotifyState_TimedNiagaraEffect::SpawnEffect(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation) const
{
    // 엔진 SpawnEffect와 같되, 캐릭터 메시에 없는 무기 소켓(Weapon_Spark 등)은 장착 무기 메시에서 찾고 User 파라미터를 넣은 뒤 활성화한다
    if (!Template || !MeshComp)
    {
        return nullptr;
    }
    UMeshComponent* TargetMesh = ROPNiagaraNotify::ResolveSocketMeshComponent(MeshComp, SocketName);
    if (!TargetMesh)
    {
        return nullptr;
    }
    UNiagaraComponent* Comp = nullptr;
    if (bAttached)
    {
        FFXSystemSpawnParameters P;
        P.SystemTemplate = Template;
        P.AttachToComponent = TargetMesh;
        P.AttachPointName = SocketName;
        P.Location = LocationOffset;
        P.Rotation = RotationOffset;
        P.Scale = Scale;
        P.LocationType = EAttachLocation::KeepRelativeOffset;
        P.bAutoDestroy = !bDestroyAtEnd;
        P.bAutoActivate = false;
        Comp = UNiagaraFunctionLibrary::SpawnSystemAttachedWithParams(P);
        if (Comp && bUseAbsoluteRotation)
        {
            Comp->SetUsingAbsoluteRotation(true);
            Comp->SetWorldRotation(RotationOffset);
        }
        // 엔진 NotifyEnd의 GetSpawnedEffect(MeshComp)는 직속 자식(bIncludeAllDescendants=false)만 찾으므로 다른 메시에 붙인 경우 Detached로 관리
        if (Comp && TargetMesh != MeshComp)
        {
            Detached.FindOrAdd(MeshComp).Add(Comp);
        }
    }
    else
    {
        const FTransform SocketTransform = TargetMesh->GetSocketTransform(SocketName);
        const FQuat Rot = bUseAbsoluteRotation ? RotationOffset.Quaternion() : SocketTransform.GetRotation() * RotationOffset.Quaternion();
        Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(TargetMesh->GetWorld(), Template, SocketTransform.TransformPosition(LocationOffset),
            Rot.Rotator(), Scale, !bDestroyAtEnd, false);
        if (Comp)
        {
            Detached.FindOrAdd(MeshComp).Add(Comp);
        }
    }
    if (Comp)
    {
        ROPNiagaraNotify::ApplyVariables(Comp, ApplyVariableFloat, ApplyVariableVector3);
        if (bApplyRateScaleAsTimeDilation && Animation)
        {
            Comp->SetCustomTimeDilation(Animation->RateScale);
        }
        Comp->Activate(true);
    }
    return Comp;
}

void UROPAnimNotifyState_TimedNiagaraEffect::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    if (!bEnabled || !ROPNiagaraNotify::PassesWeaponBrokenCondition(MeshComp, EnableWhenWeaponInListBroken, DisableWhenWeaponInListBroken))
    {
        return;
    }
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
}

void UROPAnimNotifyState_TimedNiagaraEffect::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    // 붙인 컴포넌트는 엔진 방식(태그)으로 끝낸다
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    // 붙이지 않은 컴포넌트: 이 메시에서 가장 먼저 만든 것을 끝낸다
    if (TArray<TWeakObjectPtr<UFXSystemComponent>>* List = Detached.Find(MeshComp))
    {
        while (List->Num() > 0)
        {
            TWeakObjectPtr<UFXSystemComponent> C = (*List)[0];
            List->RemoveAt(0);
            if (C.IsValid())
            {
                if (bDestroyAtEnd)
                {
                    C->DestroyComponent();
                }
                else
                {
                    C->Deactivate();
                }
                break;
            }
        }
        if (List->Num() == 0)
        {
            Detached.Remove(MeshComp);
        }
    }
}
