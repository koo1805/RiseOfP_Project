// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_SwingSFX.h"
#include <Components/SkeletalMeshComponent.h>
#include <Kismet/GameplayStatics.h>
#include <Sound/SoundBase.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Data/ActionGroup/ROPActionGroupData.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_SwingSFX::UROPAnimNotifyState_SwingSFX()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(120, 170, 230, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때도 재생마다 구간 시작을 받는다 (다른 ROP 구간 노티파이와 같은 처리) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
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

    /* 애니메이션 에디터 미리보기처럼 액션 그룹이 없으면 소리 없음 */
    const AActor* Owner = MeshComp->GetOwner();
    const UROPActionGroupComponent* ActionGroupComponent = Owner ? Owner->FindComponentByClass<UROPActionGroupComponent>() : nullptr;
    const UROPActionGroupData* ActionGroup = ActionGroupComponent ? ActionGroupComponent->GetCurrentActionGroup() : nullptr;
    USoundBase* Sound = ActionGroup ? ActionGroup->FindSwingSound(MotionType, Weight) : nullptr;
    if (nullptr == Sound)
    {
        return;
    }

    const FName Socket = (false == AttachName.IsNone() && MeshComp->DoesSocketExist(AttachName)) ? AttachName : NAME_None;
    UGameplayStatics::SpawnSoundAttached(Sound, MeshComp, Socket, FVector::ZeroVector, EAttachLocation::KeepRelativeOffset,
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
