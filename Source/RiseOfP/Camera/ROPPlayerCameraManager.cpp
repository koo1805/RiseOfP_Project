// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPPlayerCameraManager.h"
#include <Camera/ROPActionCamera.h>
#include <Engine/World.h>
#include <GameFramework/Character.h>
#include <GameFramework/PlayerController.h>

AROPActionCamera* AROPPlayerCameraManager::PlayActionCamera(TSubclassOf<AROPActionCamera> CameraClass, AActor* Target)
{
    /* 서버에도 원격 플레이어의 카메라 매니저가 있으므로 조작 중인 머신인지 확인한다 */
    ACharacter* Character = PCOwner ? PCOwner->GetPawn<ACharacter>() : nullptr;
    if (!CameraClass || !Character || !PCOwner->IsLocalController())
    {
        return nullptr;
    }

    AROPActionCamera* PreviousCamera = GetPlayingActionCamera();
    if (PreviousCamera && CameraClass.GetDefaultObject()->GetPriority() < PreviousCamera->GetPriority())
    {
        return nullptr;
    }

    const FMinimalViewInfo StartView = GetCameraCacheView();
    const FTransform StartTransform(StartView.Rotation, StartView.Location);

    AROPActionCamera* NewCamera = GetWorld()->SpawnActorDeferred<AROPActionCamera>(CameraClass, StartTransform, Character, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!NewCamera)
    {
        return nullptr;
    }

    if (!NewCamera->InitializeCamera(Character, Target, StartView))
    {
        NewCamera->Destroy();
        return nullptr;
    }

    NewCamera->FinishSpawning(StartTransform);

    if (PreviousCamera)
    {
        PreviousCamera->FinishAfter(NewCamera->GetBlendIn().BlendTime);
    }

    ActionCamera = NewCamera;
    PCOwner->SetViewTarget(NewCamera, NewCamera->GetBlendIn());

    return NewCamera;
}

void AROPPlayerCameraManager::StopActionCamera()
{
    if (AROPActionCamera* PlayingCamera = GetPlayingActionCamera())
    {
        PlayingCamera->Stop();
    }
}

AROPActionCamera* AROPPlayerCameraManager::GetPlayingActionCamera() const
{
    AROPActionCamera* Camera = ActionCamera.Get();
    return Camera && !Camera->IsStopping() ? Camera : nullptr;
}
