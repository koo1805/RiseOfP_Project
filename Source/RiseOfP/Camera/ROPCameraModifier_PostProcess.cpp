// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPCameraModifier_PostProcess.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(ROPCameraModifier_PostProcess)

void UROPCameraModifier_PostProcess::ModifyPostProcess(float DeltaTime, float& PostProcessBlendWeight, FPostProcessSettings& PostProcessSettings)
{
    /* 천천히 시작해 천천히 끝난다 (원작 시퀀스의 가중치 곡선과 같은 모양) */
    PostProcessBlendWeight = FMath::SmoothStep(0.f, 1.f, Alpha);
    PostProcessSettings = PostProcess;
}
