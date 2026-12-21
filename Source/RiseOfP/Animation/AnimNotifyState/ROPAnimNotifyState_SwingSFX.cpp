// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_SwingSFX.h"
#include <Components/SkeletalMeshComponent.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>
#include <Character/Components/ROPEquipmentActorComponent.h>
#include <Weapon/ROPWeaponBase.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_SwingSFX::UROPAnimNotifyState_SwingSFX()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(120, 170, 230, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때도 재생마다 구간 시작을 받는다 (다른 ROP 구간 노티파이와 같은 처리) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);

    WeaponSlotTag = ROPGameplayTags::Item_EquipmentSlots_Weapons;
}

void UROPAnimNotifyState_SwingSFX::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    if (nullptr == MeshComp || nullptr == MeshComp->GetWorld() || IsRunningDedicatedServer())
    {
        return;
    }

    if (false == UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 그 손에 든 무기 액터의 표에서 고른다. 애니메이션 에디터 미리보기처럼 장비가 없거나 맨손이면 소리 없음 */
    const UROPEquipmentActorComponent* EquipmentComponent = UROPGameplayFunctionLibrary::GetEquipmentActorComponent(MeshComp->GetOwner());
    const AROPWeaponBase* Weapon = EquipmentComponent ? Cast<AROPWeaponBase>(EquipmentComponent->GetEquipmentActor(WeaponSlotTag)) : nullptr;
    USoundBase* Sound = Weapon ? Weapon->FindSwingSound(MotionType, Weight) : nullptr;
    if (nullptr == Sound)
    {
        return;
    }

    FName Socket = NAME_None;
    USceneComponent* AttachComponent = Weapon->GetSwingSoundAttachComponent(Socket);
    UGameplayStatics::SpawnSoundAttached(Sound, AttachComponent, Socket, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
        false, VolumeMultiplier, PitchMultiplier);
}

FString UROPAnimNotifyState_SwingSFX::GetNotifyName_Implementation() const
{
    const UEnum* MotionEnum = StaticEnum<EROPSkillMotionType>();
    const UEnum* WeightEnum = StaticEnum<EROPSwingSoundWeight>();
    return FString::Printf(TEXT("Swing SFX (%s, %s)"),
        *MotionEnum->GetNameStringByValue(static_cast<int64>(MotionType)),
        *WeightEnum->GetNameStringByValue(static_cast<int64>(Weight)));
}
