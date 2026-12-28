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

bool UROPAnimNotifyState_CommonTrail::HasTrailAxisParam(const UNiagaraSystem* System)
{
    static const FName AxisParam(TEXT("User.TrailAxis"));
    if (!System)
    {
        return false;
    }
    const FNiagaraVariable AxisVar(FNiagaraTypeDefinition::GetVec3Def(), AxisParam);
    return System->GetExposedParameters().IndexOf(AxisVar) != INDEX_NONE;
}

FVector UROPAnimNotifyState_CommonTrail::ComputeLocalSocketAxis(const USceneComponent* TargetMesh, FName StartSocket, FName EndSocket)
{
    const FTransform StartWorld = TargetMesh->GetSocketTransform(StartSocket);
    return StartWorld.InverseTransformPosition(TargetMesh->GetSocketLocation(EndSocket));
}

bool UROPAnimNotifyState_CommonTrail::TrySpawnBetweenSockets(USceneComponent* TargetMesh, FName StartSocket, FName EndSocket, UNiagaraSystem* System, FActiveTrail& OutTrail)
{
    static const FName AxisParam(TEXT("User.TrailAxis"));
    if (!TargetMesh || !System || StartSocket.IsNone() || EndSocket.IsNone()
        || !TargetMesh->DoesSocketExist(StartSocket) || !TargetMesh->DoesSocketExist(EndSocket))
    {
        return false;
    }

    UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAttached(System, TargetMesh, StartSocket, FVector::ZeroVector, FRotator::ZeroRotator,
        EAttachLocation::KeepRelativeOffset, /*bAutoDestroy*/ true, /*bAutoActivate*/ false);
    if (!Comp)
    {
        return false;
    }

    // 끝 소켓 위치를 시작 소켓 공간으로 (스윙 시작 시점 값. 이후 NotifyTick 이 매 프레임 다시 넘긴다)
    Comp->SetVariableVec3(AxisParam, ComputeLocalSocketAxis(TargetMesh, StartSocket, EndSocket));
    Comp->Activate(true);

    OutTrail.Component = Comp;
    OutTrail.SpanMesh = TargetMesh;
    OutTrail.SpanStartSocket = StartSocket;
    OutTrail.SpanEndSocket = EndSocket;
    return true;
}

void UROPAnimNotifyState_CommonTrail::UpdateTrailAxis(const FActiveTrail& Trail)
{
    static const FName AxisParam(TEXT("User.TrailAxis"));
    UNiagaraComponent* Comp = Trail.Component.Get();
    const USceneComponent* SpanMesh = Trail.SpanMesh.Get();
    if (!Comp || !SpanMesh)
    {
        return;
    }
    if (SpanMesh->DoesSocketExist(Trail.SpanStartSocket) && SpanMesh->DoesSocketExist(Trail.SpanEndSocket))
    {
        Comp->SetVariableVec3(AxisParam, ComputeLocalSocketAxis(SpanMesh, Trail.SpanStartSocket, Trail.SpanEndSocket));
    }
}

bool UROPAnimNotifyState_CommonTrail::SpawnOnWeaponBlade(USkeletalMeshComponent* MeshComp, EROPMeshSelectionType Type, UNiagaraSystem* System, FActiveTrail& OutTrail)
{
    static const FName BladeStartR(TEXT("FX_WP_Trail_R_1_3"));
    static const FName BladeEndR(TEXT("FX_WP_Trail_R_1_1"));
    static const FName BladeStartL(TEXT("FX_WP_Trail_L_1_3"));
    static const FName BladeEndL(TEXT("FX_WP_Trail_L_1_1"));

    const bool bLeft = Type == EROPMeshSelectionType::Weapon_L;
    if (!MeshComp || !System || !(bLeft || Type == EROPMeshSelectionType::Weapon || Type == EROPMeshSelectionType::Weapon_R))
    {
        return false;
    }
    // 이 방식을 쓰겠다고 User.TrailAxis 를 둔 시스템만 (알레키노 궤적 등 기존 시스템은 그대로)
    if (!HasTrailAxisParam(System))
    {
        return false;
    }

    auto TrySpawnOnWeaponActor = [&](const AROPWeaponBase* Weapon) -> bool
    {
        USkeletalMeshComponent* Blade = Weapon ? Weapon->GetBladeMeshComponent() : nullptr;
        if (!Blade)
        {
            return false;
        }
        if (bLeft && TrySpawnBetweenSockets(Blade, BladeStartL, BladeEndL, System, OutTrail))
        {
            return true;
        }
        return TrySpawnBetweenSockets(Blade, BladeStartR, BladeEndR, System, OutTrail);
    };

    if (const AActor* Owner = MeshComp->GetOwner())
    {
        // ① 장비 컴포넌트의 무기 액터 (무기 전환으로 이전 액터가 파괴될 수 있어 매번 찾는다)
        if (const UROPEquipmentActorComponent* EquipmentComp = Owner->FindComponentByClass<UROPEquipmentActorComponent>())
        {
            const FGameplayTag SlotTag = bLeft ? ROPGameplayTags::Item_EquipmentSlots_WeaponSub : ROPGameplayTags::Item_EquipmentSlots_Weapons;
            if (TrySpawnOnWeaponActor(Cast<AROPWeaponBase>(EquipmentComp->GetEquipmentActor(SlotTag))))
            {
                return true;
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
                if (TrySpawnOnWeaponActor(ChildWeapon))
                {
                    return true;
                }
            }
        }
    }

    // ③ 별도 무기 액터 없이 몸 메시 자체의 변형 팔 등을 휘두르는 몬스터 (BigB 뼈변형: FX_L/R_Hand_03→01 또는 Spark_L/R_Start→End)
    if (bLeft)
    {
        return TrySpawnBetweenSockets(MeshComp, TEXT("FX_L_Hand_03"), TEXT("FX_L_Hand_01"), System, OutTrail)
            || TrySpawnBetweenSockets(MeshComp, TEXT("Spark_L_Start"), TEXT("Spark_L_End"), System, OutTrail);
    }
    return TrySpawnBetweenSockets(MeshComp, TEXT("FX_R_Hand_03"), TEXT("FX_R_Hand_01"), System, OutTrail)
        || TrySpawnBetweenSockets(MeshComp, TEXT("Spark_R_Start"), TEXT("Spark_R_End"), System, OutTrail);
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

    FActiveTrail Trail;
    bool bSpawned = false;
    FName EffectiveOverride = SocketNameOverride;

    // SocketNameOverride가 "FirstSocket~SecondSocket" 형식이면(원작 AnimNotifyState_Trail 변환: 들개 등 촉수 두 본 사이)
    if (!SocketNameOverride.IsNone())
    {
        FString FirstStr, SecondStr;
        if (SocketNameOverride.ToString().Split(TEXT("~"), &FirstStr, &SecondStr) && !FirstStr.IsEmpty())
        {
            EffectiveOverride = FName(*FirstStr);
            // UE Cascade AnimNotifyState_Trail은 FirstSocket=끝(Tip), SecondSocket=뿌리(Base) 관례이므로 뿌리→끝 순서로 전달
            if (!SecondStr.IsEmpty() && HasTrailAxisParam(*Found))
            {
                bSpawned = TrySpawnBetweenSockets(MeshComp, FName(*SecondStr), EffectiveOverride, *Found, Trail);
            }
        }
    }
    else
    {
        bSpawned = SpawnOnWeaponBlade(MeshComp, MeshSelectionType, *Found, Trail);
    }

    if (!bSpawned)
    {
        FName Socket;
        USceneComponent* Target = ResolveTarget(MeshComp, MeshSelectionType, EffectiveOverride, Socket);
        if (!Target)
        {
            return;
        }
        Trail.Component = UNiagaraFunctionLibrary::SpawnSystemAttached(*Found, Target, Socket, FVector::ZeroVector, FRotator::ZeroRotator,
            EAttachLocation::KeepRelativeOffset, true);
    }
    if (Trail.Component.IsValid())
    {
        Active.FindOrAdd(MeshComp).Add(Trail);
    }
}

void UROPAnimNotifyState_CommonTrail::NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyTick(MeshComp, Animation, FrameDeltaTime, EventReference);
    if (!MeshComp)
    {
        return;
    }
    if (TArray<FActiveTrail>* List = Active.Find(MeshComp))
    {
        for (int32 Idx = List->Num() - 1; Idx >= 0; --Idx)
        {
            const FActiveTrail& Trail = (*List)[Idx];
            if (Trail.Component.IsValid())
            {
                UpdateTrailAxis(Trail);
            }
            else
            {
                List->RemoveAt(Idx);
            }
        }
        if (List->Num() == 0)
        {
            Active.Remove(MeshComp);
        }
    }
}

void UROPAnimNotifyState_CommonTrail::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);
    if (TArray<FActiveTrail>* List = Active.Find(MeshComp))
    {
        while (List->Num() > 0)
        {
            const TWeakObjectPtr<UNiagaraComponent> C = (*List)[0].Component;
            List->RemoveAt(0);
            if (C.IsValid())
            {
                C->Deactivate();  // 새 띠만 멈춘다. 남은 띠는 수명대로 사라지고 컴포넌트는 자동 파괴
                break;
            }
        }
        if (List->Num() == 0)
        {
            Active.Remove(MeshComp);
        }
    }
}
