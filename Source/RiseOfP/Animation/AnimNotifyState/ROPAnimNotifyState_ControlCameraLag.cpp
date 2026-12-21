// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_ControlCameraLag.h"
#include <Components/SkeletalMeshComponent.h>
#include <GameFramework/Pawn.h>
#include <Character/Components/ROPSpringArmComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_ControlCameraLag::UROPAnimNotifyState_ControlCameraLag()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(90, 160, 220, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_ControlCameraLag::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 적용하지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    if (UROPSpringArmComponent* SpringArm = GetLocalSpringArm(MeshComp))
    {
        SpringArm->PushLagOverride(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference), CameraLagSpeed, CameraRotationLagSpeed);
    }
}

void UROPAnimNotifyState_ControlCameraLag::NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyEnd(MeshComp, Animation, EventReference);

    /* 시작을 적용하지 않은 재생이면 스프링 암 목록에 그 ID가 없어 아무 일도 없다 */
    if (UROPSpringArmComponent* SpringArm = GetLocalSpringArm(MeshComp))
    {
        SpringArm->PopLagOverride(UROPGameplayFunctionLibrary::GetNotifyMontageInstanceId(EventReference));
    }
}

FString UROPAnimNotifyState_ControlCameraLag::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Camera Lag %.0f / %.0f"), CameraLagSpeed, CameraRotationLagSpeed);
}

UROPSpringArmComponent* UROPAnimNotifyState_ControlCameraLag::GetLocalSpringArm(const USkeletalMeshComponent* MeshComp)
{
    const APawn* Pawn = MeshComp ? Cast<APawn>(MeshComp->GetOwner()) : nullptr;
    if (!Pawn || !Pawn->IsLocallyControlled())
    {
        return nullptr;
    }

    return UROPGameplayFunctionLibrary::GetSpringArmComponent(Pawn);
}
