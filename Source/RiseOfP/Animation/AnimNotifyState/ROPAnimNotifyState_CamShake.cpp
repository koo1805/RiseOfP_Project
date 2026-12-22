// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAnimNotifyState_CamShake.h"
#include <Components/SkeletalMeshComponent.h>
#include <Camera/CameraShakeBase.h>
#include <Camera/PlayerCameraManager.h>
#include <GameFramework/Pawn.h>
#include <GameFramework/PlayerController.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>

UROPAnimNotifyState_CamShake::UROPAnimNotifyState_CamShake()
{
#if WITH_EDITORONLY_DATA
    NotifyColor = FColor(220, 150, 90, 255);
#endif

    /* 같은 몽타주가 겹쳐 재생될 때 재생마다 시작을 따로 받는다 (엔진 기본은 하나로 합침) */
    NotifyStateBehaviorFlags |= static_cast<uint8>(EAnimNotifyStateBehaviorFlags::NoMergeOnConcurrentPlay);
}

void UROPAnimNotifyState_CamShake::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
    Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);

    if (!CameraShake || Scale <= 0.f)
    {
        return;
    }

    /* 끊겼거나 블렌드 아웃 중인 재생의 구간은 적용하지 않는다 */
    if (!UROPGameplayFunctionLibrary::IsNotifyMontageInstanceActive(MeshComp, EventReference))
    {
        return;
    }

    /* 이 캐릭터를 조작 중인 플레이어의 화면만 흔든다 */
    const APawn* Pawn = MeshComp ? Cast<APawn>(MeshComp->GetOwner()) : nullptr;
    if (!Pawn || !Pawn->IsLocallyControlled())
    {
        return;
    }

    const APlayerController* PlayerController = Cast<APlayerController>(Pawn->GetController());
    if (PlayerController && PlayerController->PlayerCameraManager)
    {
        PlayerController->PlayerCameraManager->StartCameraShake(CameraShake, Scale);
    }
}

FString UROPAnimNotifyState_CamShake::GetNotifyName_Implementation() const
{
    return FString::Printf(TEXT("Cam Shake %s"), CameraShake ? *CameraShake->GetName() : TEXT("(none)"));
}
