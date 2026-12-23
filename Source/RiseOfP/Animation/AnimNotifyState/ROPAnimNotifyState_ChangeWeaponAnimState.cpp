// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_ChangeWeaponAnimState.h"
#include <Components/SkeletalMeshComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <Weapon/ROPWeaponAnimInstance.h>
#include <Weapon/ROPWeaponBase.h>

UROPAnimNotifyState_ChangeWeaponAnimState::UROPAnimNotifyState_ChangeWeaponAnimState()
{
    SlotTag = ROPGameplayTags::Item_EquipmentSlots_Weapons;

#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(200, 150, 90, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_ChangeWeaponAnimState::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 적용하지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    const int32 MontageInstanceId = UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference);

    TArray<UROPWeaponAnimInstance*> AnimInstances;
    GatherWeaponAnimInstances(MeshComp, AnimInstances);
    for (UROPWeaponAnimInstance* AnimInstance : AnimInstances)
    {
        AnimInstance->PushStateOverride(MontageInstanceId, this, AnimStateName);
    }
}

void UROPAnimNotifyState_ChangeWeaponAnimState::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    /* 시작을 적용하지 않은 재생이면 목록에 그 요청이 없어 아무 일도 없다 */
    const int32 MontageInstanceId = UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference);

    TArray<UROPWeaponAnimInstance*> AnimInstances;
    GatherWeaponAnimInstances(MeshComp, AnimInstances);
    for (UROPWeaponAnimInstance* AnimInstance : AnimInstances)
    {
        AnimInstance->PopStateOverride(MontageInstanceId, this);
    }
}

FString UROPAnimNotifyState_ChangeWeaponAnimState::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Weapon Anim : %s"), *AnimStateName.ToString());
}

void UROPAnimNotifyState_ChangeWeaponAnimState::GatherWeaponAnimInstances(const USkeletalMeshComponent* MeshComp, TArray<UROPWeaponAnimInstance*>& OutAnimInstances) const
{
    const AActor* OwnerActor = MeshComp ? MeshComp->GetOwner() : nullptr;
    const UROPEquipmentActorComponent* EquipmentComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(OwnerActor);
    const AROPWeaponBase* Weapon = EquipmentComponent ? Cast<AROPWeaponBase>(EquipmentComponent->GetEquipmentActor(SlotTag)) : nullptr;
    if (!Weapon)
    {
        return;
    }

    auto AddFromMesh = [&OutAnimInstances](const USkeletalMeshComponent* WeaponMesh)
    {
        if (UROPWeaponAnimInstance* AnimInstance = WeaponMesh ? Cast<UROPWeaponAnimInstance>(WeaponMesh->GetAnimInstance()) : nullptr)
        {
            OutAnimInstances.Add(AnimInstance);
        }
    };

    if (WeaponPart != EROPWeaponAnimPart::BladeOnly)
    {
        AddFromMesh(Weapon->GetHandleMeshComponent());
    }

    if (WeaponPart != EROPWeaponAnimPart::HandleOnly)
    {
        AddFromMesh(Weapon->GetBladeMeshComponent());
    }
}
