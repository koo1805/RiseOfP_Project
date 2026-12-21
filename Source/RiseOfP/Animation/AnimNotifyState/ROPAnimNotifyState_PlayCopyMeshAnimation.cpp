// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_PlayCopyMeshAnimation.h"
#include <Components/SkeletalMeshComponent.h>
#include <Animation/AnimMontage.h>
#include <Materials/MaterialInterface.h>
#include <Character/ROPCharacterBase.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_PlayCopyMeshAnimation::UROPAnimNotifyState_PlayCopyMeshAnimation()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(200, 90, 160, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_PlayCopyMeshAnimation::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 적용하지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    if (AROPCharacterBase* Character = GetOwnerCharacter(MeshComp))
    {
        Character->BeginCopyMeshAnimation(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference), MontageToPlay, CopyMeshMaterial);
    }
}

void UROPAnimNotifyState_PlayCopyMeshAnimation::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    /* 분신을 만들지 않은 재생이면 캐릭터 목록에 그 ID가 없어 아무 일도 없다 */
    if (AROPCharacterBase* Character = GetOwnerCharacter(MeshComp))
    {
        Character->EndCopyMeshAnimation(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference));
    }
}

FString UROPAnimNotifyState_PlayCopyMeshAnimation::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Copy Mesh : %s"), *GetNameSafe(MontageToPlay));
}

AROPCharacterBase* UROPAnimNotifyState_PlayCopyMeshAnimation::GetOwnerCharacter(const USkeletalMeshComponent* MeshComp)
{
    /* 캐릭터의 본체 메시에서 불린 노티파이만 (분신 메시에서 불리면 무시 : 분신이 분신을 만들지 않게) */
    AROPCharacterBase* Character = MeshComp ? Cast<AROPCharacterBase>(MeshComp->GetOwner()) : nullptr;
    return Character && Character->GetMesh() == MeshComp ? Character : nullptr;
}
