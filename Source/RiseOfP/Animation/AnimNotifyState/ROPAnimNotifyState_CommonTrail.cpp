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

namespace ROPCommonTrail
{
    static const FName AxisParam(TEXT("User.TrailAxis"));

    bool HasTrailAxisParam(const UNiagaraSystem* System)
    {
        if (!System)
        {
            return false;
        }
        const FNiagaraVariable AxisVar(FNiagaraTypeDefinition::GetVec3Def(), AxisParam);
        return System->GetExposedParameters().IndexOf(AxisVar) != INDEX_NONE;
    }

    UNiagaraComponent* TrySpawnBetweenSockets(USceneComponent* TargetMesh, const FName& StartSock, const FName& EndSock, UNiagaraSystem* System)
    {
        if (!TargetMesh || !System || StartSock.IsNone() || EndSock.IsNone()
            || !TargetMesh->DoesSocketExist(StartSock) || !TargetMesh->DoesSocketExist(EndSock))
        {
            return nullptr;
        }
        // 끝 소켓 위치를 시작 소켓 공간으로 (지금 자세 기준; 칼날이 접히고 펴지는 무기나 촉수 본도 그때 길이로)
        const FTransform StartWorld = TargetMesh->GetSocketTransform(StartSock);
        const FVector Axis = StartWorld.InverseTransformPosition(TargetMesh->GetSocketLocation(EndSock));

        UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(System, TargetMesh, StartSock, FVector::ZeroVector, FRotator::ZeroRotator,
            EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
        if (Comp)
        {
            Comp->SetVariableVec3(AxisParam, Axis);
            Comp->Activate(true);
        }
        return Comp;
    }
}

UNiagaraComponent* UROPAnimNotifyState_CommonTrail::SpawnOnWeaponBlade(USkeletalMeshComponent* MeshComp, EROPMeshSelectionType Type, UNiagaraSystem* System)
{
    using namespace ROPCommonTrail;
    static const FName BladeStartR(TEXT("FX_WP_Trail_R_1_3"));
    static const FName BladeEndR(TEXT("FX_WP_Trail_R_1_1"));
    static const FName BladeStartL(TEXT("FX_WP_Trail_L_1_3"));
    static const FName BladeEndL(TEXT("FX_WP_Trail_L_1_1"));

    const bool bLeft = Type == EROPMeshSelectionType::Weapon_L;
    if (!MeshComp || !System || !(bLeft || Type == EROPMeshSelectionType::Weapon || Type == EROPMeshSelectionType::Weapon_R))
    {
        return nullptr;
    }
    // 이 방식을 쓰겠다고 User.TrailAxis 를 둔 시스템만 (알레키노 궤적 등 기존 시스템은 그대로)
    if (!HasTrailAxisParam(System))
    {
        return nullptr;
    }

    auto TrySpawnOnWeaponActor = [&](const AROPWeaponBase* Weapon) -> UNiagaraComponent*
    {
        USkeletalMeshComponent* Blade = Weapon ? Weapon->GetBladeMeshComponent() : nullptr;
        if (!Blade)
        {
            return nullptr;
        }
        if (bLeft)
        {
            if (UNiagaraComponent* C = TrySpawnBetweenSockets(Blade, BladeStartL, BladeEndL, System))
            {
                return C;
            }
        }
        return TrySpawnBetweenSockets(Blade, BladeStartR, BladeEndR, System);
    };

    if (const AActor* Owner = MeshComp->GetOwner())
    {
        // ① 장비 컴포넌트의 무기 액터 (무기 전환으로 이전 액터가 파괴될 수 있어 매번 찾는다)
        if (const UROPEquipmentActorComponent* EquipmentComp = Owner->FindComponentByClass<UROPEquipmentActorComponent>())
        {
            const FGameplayTag SlotTag = bLeft ? ROPGameplayTags::Item_EquipmentSlots_WeaponSub : ROPGameplayTags::Item_EquipmentSlots_Weapons;
            if (UNiagaraComponent* C = TrySpawnOnWeaponActor(Cast<AROPWeaponBase>(EquipmentComp->GetEquipmentActor(SlotTag))))
            {
                return C;
            }
        }

        // ② 소유 액터에 직접 부착된 자식 무기 액터 (몬스터 무기 프리뷰·BeginPlay 임시 부착 등)
        TArray<AActor*> AttachedActors;
        Owner->GetAttachedActors(AttachedActors);
        for (const AActor* Child : AttachedActors)
        {
            const AROPWeaponBase* ChildWeapon = Cast<AROPWeaponBase>(Child);
            if (!ChildWeapon)
            {
                continue;
            }
            const FName AttachSock = ChildWeapon->GetAttachParentSocketName();
            const bool bAttachedLeft = AttachSock.ToString().Contains(TEXT("_L"));
            if (bLeft == bAttachedLeft || AttachedActors.Num() == 1)
            {
                if (UNiagaraComponent* C = TrySpawnOnWeaponActor(ChildWeapon))
                {
                    return C;
                }
            }
        }
    }

    // ③ 별도 무기 액터 없이 몸 메시 자체의 변형 팔 등을 휘두르는 몬스터 (BigB 뼈변형: FX_L/R_Hand_03→01 또는 Spark_L/R_Start→End)
    if (bLeft)
    {
        if (UNiagaraComponent* C = TrySpawnBetweenSockets(MeshComp, TEXT("FX_L_Hand_03"), TEXT("FX_L_Hand_01"), System))
        {
            return C;
        }
        return TrySpawnBetweenSockets(MeshComp, TEXT("Spark_L_Start"), TEXT("Spark_L_End"), System);
    }
    if (UNiagaraComponent* C = TrySpawnBetweenSockets(MeshComp, TEXT("FX_R_Hand_03"), TEXT("FX_R_Hand_01"), System))
    {
        return C;
    }
    return TrySpawnBetweenSockets(MeshComp, TEXT("Spark_R_Start"), TEXT("Spark_R_End"), System);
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

    UNiagaraComponent* Comp = nullptr;
    FName EffectiveOverride = SocketNameOverride;

    // SocketNameOverride가 "FirstSocket~SecondSocket" 형식이면(원작 AnimNotifyState_Trail 변환: 들개 등 촉수 두 본 사이)
    if (!SocketNameOverride.IsNone())
    {
        FString FirstStr, SecondStr;
        if (SocketNameOverride.ToString().Split(TEXT("~"), &FirstStr, &SecondStr) && !FirstStr.IsEmpty())
        {
            EffectiveOverride = FName(*FirstStr);
            // UE Cascade AnimNotifyState_Trail은 FirstSocket=끝(Tip), SecondSocket=뿌리(Base) 관례이므로 뿌리→끝 순서로 전달
            if (!SecondStr.IsEmpty() && ROPCommonTrail::HasTrailAxisParam(*Found))
            {
                Comp = ROPCommonTrail::TrySpawnBetweenSockets(MeshComp, FName(*SecondStr), EffectiveOverride, *Found);
            }
        }
    }
    else
    {
        Comp = SpawnOnWeaponBlade(MeshComp, MeshSelectionType, *Found);
    }

    if (!Comp)
    {
        FName Socket;
        USceneComponent* Target = ResolveTarget(MeshComp, MeshSelectionType, EffectiveOverride, Socket);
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
