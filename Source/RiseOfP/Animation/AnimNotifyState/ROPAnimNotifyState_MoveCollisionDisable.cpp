// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_MoveCollisionDisable.h"
#include <Components/SkeletalMeshComponent.h>
#include <Character/ROPCharacterBase.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_MoveCollisionDisable::UROPAnimNotifyState_MoveCollisionDisable()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(200, 120, 60, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_MoveCollisionDisable::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 적용하지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 애니메이션 에디터 미리보기처럼 우리 캐릭터가 아니면 아무것도 하지 않는다 */
    if (AROPCharacterBase* Character = GetOwnerCharacter(MeshComp))
    {
        Character->PushMoveCollisionDisable(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference));
    }
}

void UROPAnimNotifyState_MoveCollisionDisable::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    /* 시작을 적용하지 않은 재생이면 캐릭터 목록에 그 ID가 없어 아무 일도 없다 */
    if (AROPCharacterBase* Character = GetOwnerCharacter(MeshComp))
    {
        Character->PopMoveCollisionDisable(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference));
    }
}

FString UROPAnimNotifyState_MoveCollisionDisable::GetNotifyName_Implementation() const
{
    return TEXT("Move Collision Disable");
}

AROPCharacterBase* UROPAnimNotifyState_MoveCollisionDisable::GetOwnerCharacter(const USkeletalMeshComponent* MeshComp)
{
    return MeshComp ? Cast<AROPCharacterBase>(MeshComp->GetOwner()) : nullptr;
}
