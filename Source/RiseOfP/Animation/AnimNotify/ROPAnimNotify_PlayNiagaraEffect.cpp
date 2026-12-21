// Fill out your copyright notice in the Description page of Project Settings.

#include "ROPAnimNotify_PlayNiagaraEffect.h"
#include "Animation/Defines/ROPNiagaraNotifyTypes.h"

#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Components/MeshComponent.h>
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Actor.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <NiagaraComponent.h>
#include <NiagaraFunctionLibrary.h>
#include <NiagaraSystem.h>
#include <Weapon/ROPWeaponBase.h>

namespace ROPNiagaraNotify
{
    static UMeshComponent* FindActorMeshWithSocket(const AActor* TargetActor, const USkeletalMeshComponent* IgnoreMesh, const FName& SocketName)
    {
        if (!TargetActor)
        {
            return nullptr;
        }
        if (const AROPWeaponBase* Weapon = Cast<AROPWeaponBase>(TargetActor))
        {
            if (USkeletalMeshComponent* Blade = Weapon->GetBladeMeshComponent(); Blade && Blade != IgnoreMesh && Blade->DoesSocketExist(SocketName))
            {
                return Blade;
            }
            if (USkeletalMeshComponent* Handle = Weapon->GetHandleMeshComponent(); Handle && Handle != IgnoreMesh && Handle->DoesSocketExist(SocketName))
            {
                return Handle;
            }
        }
        TInlineComponentArray<UMeshComponent*> Meshes(TargetActor);
        for (UMeshComponent* MC : Meshes)
        {
            if (MC && MC != IgnoreMesh && MC->DoesSocketExist(SocketName))
            {
                return MC;
            }
        }
        return nullptr;
    }

    UMeshComponent* ResolveSocketMeshComponent(USkeletalMeshComponent* MeshComp, const FName& SocketName)
    {
        if (!MeshComp)
        {
            return nullptr;
        }
        if (SocketName.IsNone() || MeshComp->DoesSocketExist(SocketName))
        {
            return MeshComp;
        }
        // ⓪ 재생 메시에 붙은 메시 컴포넌트 (분신 메시에 붙은 무기 복사본 : 숨겨 둔 본체 무기보다 먼저)
        TArray<USceneComponent*> MeshChildren;
        MeshComp->GetChildrenComponents(false, MeshChildren);
        for (USceneComponent* Child : MeshChildren)
        {
            UMeshComponent* ChildMesh = Cast<UMeshComponent>(Child);
            if (ChildMesh && ChildMesh->GetOwner() == MeshComp->GetOwner() && ChildMesh->DoesSocketExist(SocketName))
            {
                return ChildMesh;
            }
        }

        const AActor* Owner = MeshComp->GetOwner();
        if (!Owner)
        {
            return nullptr;
        }

        // ① 장착 액터 컴포넌트 (주 무기 → 보조 무기 → 기타 슬롯)
        if (const UROPEquipmentActorComponent* EquipmentComp = Owner->FindComponentByClass<UROPEquipmentActorComponent>())
        {
            if (UMeshComponent* Found = FindActorMeshWithSocket(EquipmentComp->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_Weapons), MeshComp, SocketName))
            {
                return Found;
            }
            if (UMeshComponent* Found = FindActorMeshWithSocket(EquipmentComp->GetEquipmentActor(ROPGameplayTags::Item_EquipmentSlots_WeaponSub), MeshComp, SocketName))
            {
                return Found;
            }
            for (const FROPEquipmentActorEntry& Entry : EquipmentComp->GetEquipmentActorEntries())
            {
                if (UMeshComponent* Found = FindActorMeshWithSocket(Entry.Actor, MeshComp, SocketName))
                {
                    return Found;
                }
            }
        }

        // ② 소유 액터의 무기 태그 메시 컴포넌트(ROPWeapon_R / ROPWeapon_L) 우선, 없으면 다른 메시 컴포넌트
        TInlineComponentArray<UMeshComponent*> OwnerMeshes(Owner);
        for (UMeshComponent* MC : OwnerMeshes)
        {
            if (MC && MC != MeshComp && (MC->ComponentHasTag(TEXT("ROPWeapon_R")) || MC->ComponentHasTag(TEXT("ROPWeapon_L"))) && MC->DoesSocketExist(SocketName))
            {
                return MC;
            }
        }
        for (UMeshComponent* MC : OwnerMeshes)
        {
            if (MC && MC != MeshComp && MC->DoesSocketExist(SocketName))
            {
                return MC;
            }
        }

        // ③ 소유 액터에 붙은 자식 액터 (프리뷰·몬스터 무기 액터 등)
        TArray<AActor*> AttachedActors;
        Owner->GetAttachedActors(AttachedActors);
        for (const AActor* ChildActor : AttachedActors)
        {
            if (UMeshComponent* Found = FindActorMeshWithSocket(ChildActor, MeshComp, SocketName))
            {
                return Found;
            }
        }
        return nullptr;
    }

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
    // 엔진 SpawnEffect와 같되, 캐릭터 메시에 없는 무기 소켓은 장착 무기 메시에서 찾고 User 파라미터를 넣은 뒤 활성화한다
    if (!Template || !MeshComp || Template->IsLooping())
    {
        return nullptr;
    }
    UMeshComponent* TargetMesh = ROPNiagaraNotify::ResolveSocketMeshComponent(MeshComp, SocketName);
    if (!TargetMesh)
    {
        TargetMesh = MeshComp;
    }
    UNiagaraComponent* Comp = nullptr;
    const FTransform SocketTransform = TargetMesh->GetSocketTransform(SocketName);
    if (Attached)
    {
        Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(Template, TargetMesh, SocketName, LocationOffset, RotationOffset,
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
        Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(TargetMesh->GetWorld(), Template, SocketTransform.TransformPosition(LocationOffset),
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
