// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSpringArmComponent.h"

UROPSpringArmComponent::UROPSpringArmComponent()
{
}

void UROPSpringArmComponent::PushLagOverride(int32 SourceId, float InCameraLagSpeed, float InCameraRotationLagSpeed)
{
    if (!bHasSavedLag)
    {
        SavedCameraLagSpeed = CameraLagSpeed;
        SavedCameraRotationLagSpeed = CameraRotationLagSpeed;
        bHasSavedLag = true;
    }

    FLagOverride& Override = LagOverrides.AddDefaulted_GetRef();
    Override.SourceId = SourceId;
    Override.CameraLagSpeed = InCameraLagSpeed;
    Override.CameraRotationLagSpeed = InCameraRotationLagSpeed;

    RefreshLagOverride();
}

void UROPSpringArmComponent::PopLagOverride(int32 SourceId)
{
    /* 같은 출처가 여러 개면 가장 나중 것부터 뺀다 */
    for (int32 Index = LagOverrides.Num() - 1; Index >= 0; --Index)
    {
        if (LagOverrides[Index].SourceId == SourceId)
        {
            LagOverrides.RemoveAt(Index);
            RefreshLagOverride();
            return;
        }
    }
}

void UROPSpringArmComponent::RefreshLagOverride()
{
    if (!bHasSavedLag)
    {
        return;
    }

    if (LagOverrides.IsEmpty())
    {
        CameraLagSpeed = SavedCameraLagSpeed;
        CameraRotationLagSpeed = SavedCameraRotationLagSpeed;
        bHasSavedLag = false;
        return;
    }

    const FLagOverride& Top = LagOverrides.Last();
    CameraLagSpeed = Top.CameraLagSpeed > 0.f ? Top.CameraLagSpeed : SavedCameraLagSpeed;
    CameraRotationLagSpeed = Top.CameraRotationLagSpeed > 0.f ? Top.CameraRotationLagSpeed : SavedCameraRotationLagSpeed;
}
