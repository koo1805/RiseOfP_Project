// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Camera/PlayerCameraManager.h>
#include "ROPPlayerCameraManager.generated.h"

class AROPActionCamera;

/**
 * 플레이어의 카메라 매니저 (원작 LCameraManager)
 *
 * 연출 카메라(AROPActionCamera)를 켜고 끄고, 지금 켜진 연출이 무엇인지 기억한다. 한 번에 하나만 켠다.
 * 화면은 조작 중인 머신에만 있으므로 다른 머신에서 부르면 아무 일도 없다.
 * 부르는 쪽은 UROPGameplayFunctionLibrary::GetROPPlayerCameraManager()로 찾는다.
 */
UCLASS()
class RISEOFP_API AROPPlayerCameraManager : public APlayerCameraManager
{
    GENERATED_BODY()

#pragma region[Member Functions]
public:
    /* 연출 카메라를 켠다. Target = 연출이 바라볼 대상 (연출에 따라 없어도 된다)
       켜진 연출이 있으면 우선순위가 같거나 높을 때만 이어받는다. 켜지 못하면 nullptr */
    UFUNCTION(BlueprintCallable, Category = "ActionCamera")
    AROPActionCamera* PlayActionCamera(TSubclassOf<AROPActionCamera> CameraClass, AActor* Target);

    /* 켜진 연출을 끝내고 평소 카메라로 돌아간다. 없으면 아무 일도 없다 */
    UFUNCTION(BlueprintCallable, Category = "ActionCamera")
    void StopActionCamera();

    /* 지금 켜진 연출. 평소 카메라로 돌아가는 중이면 이미 끝난 것으로 본다 (nullptr) */
    UFUNCTION(BlueprintPure, Category = "ActionCamera")
    AROPActionCamera* GetPlayingActionCamera() const;
#pragma endregion

#pragma region[Member Variables]
private:
    /* 마지막에 켠 연출. 돌아오면 스스로 사라진다 */
    TWeakObjectPtr<AROPActionCamera> ActionCamera;
#pragma endregion
};
