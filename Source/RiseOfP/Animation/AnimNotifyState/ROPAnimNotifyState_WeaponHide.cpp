// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_WeaponHide.h"
#include <Components/SkeletalMeshComponent.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_WeaponHide::UROPAnimNotifyState_WeaponHide()
{
    SlotTag = ROPGameplayTags::Item_EquipmentSlots_Weapons;
}

void UROPAnimNotifyState_WeaponHide::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    SetHidden(MeshComp, true);
}

void UROPAnimNotifyState_WeaponHide::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    SetHidden(MeshComp, false);
}

FString UROPAnimNotifyState_WeaponHide::GetNotifyName_Implementation() const
{
    return TEXT("WeaponHide");
}

void UROPAnimNotifyState_WeaponHide::SetHidden(USkeletalMeshComponent* MeshComp, bool bHidden) const
{
    /* 애니메이션 에디터 미리보기처럼 장비 액터 컴포넌트가 없는 소유자면 아무것도 하지 않는다 */
    const AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
    UROPEquipmentActorComponent* EquipmentActorComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(Owner);
    if (!EquipmentActorComponent)
    {
        return;
    }

    EquipmentActorComponent->SetEquipmentActorHidden(SlotTag, bHidden);
}
