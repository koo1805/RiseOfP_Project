// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotifyState_CommonTrail.h"

#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Actor.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>

FString UROPAnimNotifyState_CommonTrail::GetNotifyName_Implementation() const
{
    const TObjectPtr<UNiagaraSystem>* S = TrailList.Find(Condition);
    return (S && *S) ? (*S)->GetName() + TEXT(" (Trail)") : TEXT("Common Trail (ROP)");
}

USceneComponent* UROPAnimNotifyState_CommonTrail::ResolveTarget(USkeletalMeshComponent* MeshComp, EROPMeshSelectionType Type, FName Override, FName& OutSocket)
{
    OutSocket = NAME_None;
    if (!MeshComp)
    {
        return nullptr;
    }
    if (!Override.IsNone())
    {
        OutSocket = Override;
        return MeshComp;
    }
    const bool bLeft = Type == EROPMeshSelectionType::Weapon_L;
    const bool bWeapon = bLeft || Type == EROPMeshSelectionType::Weapon || Type == EROPMeshSelectionType::Weapon_R;
    if (!bWeapon)
    {
        return MeshComp;
    }
    // ① 무기 컴포넌트 (태그)
    if (const AActor* Owner = MeshComp->GetOwner())
    {
        const FName Tag = bLeft ? TEXT("ROPWeapon_L") : TEXT("ROPWeapon_R");
        TInlineComponentArray<USceneComponent*> Comps(Owner);
        for (USceneComponent* C : Comps)
        {
            if (C && C->ComponentHasTag(Tag))
            {
                static const FName TrailSocket(TEXT("Trail"));
                OutSocket = C->DoesSocketExist(TrailSocket) ? TrailSocket : NAME_None;
                return C;
            }
        }
    }
    // ② 캐릭터 메시의 무기 소켓
    static const FName Right[] = { TEXT("BN_Weapon_R_Real"), TEXT("BN_Weapon_R"), TEXT("Weapon_R"), TEXT("BN_R_ArmWeapon") };
    static const FName Left[] = { TEXT("BN_Weapon_L_Real"), TEXT("BN_Weapon_L"), TEXT("Weapon_L"), TEXT("BN_L_ArmWeapon") };
    for (const FName& N : bLeft ? Left : Right)
    {
        if (MeshComp->DoesSocketExist(N))
        {
            OutSocket = N;
            break;
        }
    }
    return MeshComp;
}

void UROPAnimNotifyState_CommonTrail::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
    const TObjectPtr<UNiagaraSystem>* Found = TrailList.Find(Condition);
    if (!Found || !*Found)
    {
        Found = TrailList.Find(EROPTrailConditionType::Normal);
    }
    if (!MeshComp || !Found || !*Found)
    {
        return;
    }
    FName Socket;
    USceneComponent* Target = ResolveTarget(MeshComp, MeshSelectionType, SocketNameOverride, Socket);
    if (!Target)
    {
        return;
    }
    UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(*Found, Target, Socket, FVector::ZeroVector, FRotator::ZeroRotator,
        EAttachLocation::KeepRelativeOffset, true);
    if (Comp)
    {
        Active.FindOrAdd(MeshComp).Add(Comp);
    }
}

void UROPAnimNotifyState_CommonTrail::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (TArray<TWeakObjectPtr<UNiagaraComponent>>* List = Active.Find(MeshComp))
    {
        while (List->Num() > 0)
        {
            TWeakObjectPtr<UNiagaraComponent> C = (*List)[0];
            List->RemoveAt(0);
            if (C.IsValid())
            {
                C->Deactivate();  // 새 띠만 멈춘다. 남은 띠는 수명(0.3 s)대로 사라지고 컴포넌트는 자동 파괴
                break;
            }
        }
        if (List->Num() == 0)
        {
            Active.Remove(MeshComp);
        }
    }
}
