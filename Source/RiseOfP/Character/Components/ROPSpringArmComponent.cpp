// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPSpringArmComponent.h"

UROPSpringArmComponent::UROPSpringArmComponent()
{
}

void UROPSpringArmComponent::PushLagOverride(int32 SourceId, float InCameraLagSpeed, float InCameraRotationLagSpeed)
{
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

void UROPSpringArmComponent::SetMinRotationLagSpeed(float InMinRotationLagSpeed)
{
    const float NewMin = FMath::Max(0.f, InMinRotationLagSpeed);
    if (FMath::IsNearlyEqual(MinRotationLagSpeed, NewMin))
    {
        return;
    }

    MinRotationLagSpeed = NewMin;
    RefreshLagOverride();
}

void UROPSpringArmComponent::RefreshLagOverride()
{
    const bool bAnyRequest = !LagOverrides.IsEmpty() || MinRotationLagSpeed > 0.f;

    /* 첫 요청이 올 때 원래 값을 기억한다 */
    if (!bHasSavedLag)
    {
        if (!bAnyRequest)
        {
            return;
        }

        SavedCameraLagSpeed = CameraLagSpeed;
        SavedCameraRotationLagSpeed = CameraRotationLagSpeed;
        bHasSavedLag = true;
    }

    float NewLagSpeed = SavedCameraLagSpeed;
    float NewRotationLagSpeed = SavedCameraRotationLagSpeed;

    if (!LagOverrides.IsEmpty())
    {
        const FLagOverride& Top = LagOverrides.Last();
        NewLagSpeed = Top.CameraLagSpeed > 0.f ? Top.CameraLagSpeed : SavedCameraLagSpeed;
        NewRotationLagSpeed = Top.CameraRotationLagSpeed > 0.f ? Top.CameraRotationLagSpeed : SavedCameraRotationLagSpeed;
    }

    /* 최소 회전 속도는 덮어쓰기 요청과 상관없이 더 빠른 쪽으로만 적용된다 */
    CameraLagSpeed = NewLagSpeed;
    CameraRotationLagSpeed = FMath::Max(NewRotationLagSpeed, MinRotationLagSpeed);

    if (!bAnyRequest)
    {
        bHasSavedLag = false;
    }
}
