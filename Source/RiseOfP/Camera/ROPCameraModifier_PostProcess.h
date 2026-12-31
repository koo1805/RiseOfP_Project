// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Camera/CameraModifier.h>
#include <Engine/Scene.h>
#include "ROPCameraModifier_PostProcess.generated.h"

/**
 * 화면에 후처리를 서서히 덮는 카메라 모디파이어
 *
 * 카메라 매니저에 추가하면 AlphaInTime 동안 PostProcess로 바뀌고, DisableModifier()를 부르면 AlphaOutTime 동안 돌아온다.
 * 값은 이 클래스를 상속한 블루프린트에서 정한다. 화면은 조작 중인 머신에만 있으므로 그 머신에서만 추가한다.
 */
UCLASS(Abstract)
class RISEOFP_API UROPCameraModifier_PostProcess : public UCameraModifier
{
    GENERATED_BODY()

protected:
    virtual void ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings) override;

private:
    /* 다 덮였을 때의 화면. 체크한 항목만 바뀐다 */
    UPROPERTY(EditDefaultsOnly, Category = "PostProcess")
    FPostProcessSettings PostProcess;
};
