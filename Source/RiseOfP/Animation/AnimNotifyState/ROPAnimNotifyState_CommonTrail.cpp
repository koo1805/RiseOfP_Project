// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotifyState_CommonTrail.h"

#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Actor.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>

#include <Character/Components/ROPEquipmentActorComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Weapon/ROPWeaponBase.h>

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

UNiagaraComponent* UROPAnimNotifyState_CommonTrail::SpawnOnWeaponBlade(USkeletalMeshComponent* MeshComp, EROPMeshSelectionType Type, UNiagaraSystem* System)
{
    static const FName AxisParam(TEXT("User.TrailAxis"));
    static const FName StartSocket(TEXT("FX_WP_Trail_R_1_3"));
    static const FName EndSocket(TEXT("FX_WP_Trail_R_1_1"));

    const bool bLeft = Type == EROPMeshSelectionType::Weapon_L;
    if (!MeshComp || !System || !(bLeft || Type == EROPMeshSelectionType::Weapon || Type == EROPMeshSelectionType::Weapon_R))
    {
        return nullptr;
    }
    // 이 방식을 쓰겠다고 User.TrailAxis 를 둔 시스템만 (알레키노 궤적 등 기존 시스템은 그대로)
    const FNiagaraVariable AxisVar(FNiagaraTypeDefinition::GetVec3Def(), AxisParam);
    if (System->GetExposedParameters().IndexOf(AxisVar) == INDEX_NONE)
    {
        return nullptr;
    }
    const AActor* Owner = MeshComp->GetOwner();
    const UROPEquipmentActorComponent* EquipmentComp = Owner ? Owner->FindComponentByClass<UROPEquipmentActorComponent>() : nullptr;
    if (!EquipmentComp)
    {
        return nullptr;
    }
    // 무기 액터는 매번 찾는다 (무기 전환으로 이전 액터가 파괴될 수 있음)
    const FGameplayTag SlotTag = bLeft ? ROPGameplayTags::Item_EquipmentSlots_WeaponSub : ROPGameplayTags::Item_EquipmentSlots_Weapons;
    const AROPWeaponBase* Weapon = Cast<AROPWeaponBase>(EquipmentComp->GetEquipmentActor(SlotTag));
    USkeletalMeshComponent* Blade = Weapon ? Weapon->GetBladeMeshComponent() : nullptr;
    if (!Blade || !Blade->DoesSocketExist(StartSocket) || !Blade->DoesSocketExist(EndSocket))
    {
        return nullptr;
    }
    // 끝 소켓 위치를 시작 소켓 공간으로 (지금 자세 기준; 칼날이 접히고 펴지는 무기도 그때 길이로)
    const FTransform StartWorld = Blade->GetSocketTransform(StartSocket);
    const FVector Axis = StartWorld.InverseTransformPosition(Blade->GetSocketLocation(EndSocket));

    UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(System, Blade, StartSocket, FVector::ZeroVector, FRotator::ZeroRotator,
        EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
    if (Comp)
    {
        Comp->SetVariableVec3(AxisParam, Axis);
        Comp->Activate(true);
    }
    return Comp;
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
    UNiagaraComponent* Comp = SocketNameOverride.IsNone() ? SpawnOnWeaponBlade(MeshComp, MeshSelectionType, *Found) : nullptr;
    if (!Comp)
    {
        FName Socket;
        USceneComponent* Target = ResolveTarget(MeshComp, MeshSelectionType, SocketNameOverride, Socket);
        if (!Target)
        {
            return;
        }
        Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(*Found, Target, Socket, FVector::ZeroVector, FRotator::ZeroRotator,
            EAttachLocation::KeepRelativeOffset, true);
    }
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
