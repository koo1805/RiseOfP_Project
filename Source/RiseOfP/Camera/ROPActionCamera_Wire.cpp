// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPActionCamera_Wire.h"
#include <GameFramework/Character.h>

AROPActionCamera_Wire::AROPActionCamera_Wire()
{
    Duration = 1.f;
    CameraDistance = 300.f;

    BlendIn.BlendTime = 0.1f;
    BlendIn.BlendFunction = VTBlend_EaseIn;
    BlendIn.BlendExp = 2.f;
    BlendOut.BlendTime = 0.3f;
    BlendOut.BlendFunction = VTBlend_Cubic;

    /* 원작 커브의 키. 끝나고 돌아오는 동안 0이 되어 평소 카메라와 이어진다 */
    FRichCurve* Side = SideCurve.GetRichCurve();
    Side->AddKey(0.f, 1.f);
    Side->AddKey(0.95f, 1.f);
    Side->AddKey(1.14f, 0.f);

    FRichCurve* FOV = FOVCurve.GetRichCurve();
    FOV->AddKey(0.f, 0.f);
    FOV->AddKey(0.29f, 0.1f);
    FOV->AddKey(0.35f, 1.f);
    FOV->AddKey(0.83f, 1.f);
    FOV->AddKey(0.94f, 0.f);
}

bool AROPActionCamera_Wire::OnStartCamera(const FMinimalViewInfo& StartView)
{
    if (!GetTarget())
    {
        return false;
    }

    const FVector CameraForward = StartView.Rotation.Vector();
    const FVector ToCharacter = GetOwnerCharacter()->GetActorLocation() - StartView.Location;
    const bool bCharacterInFront = FVector::DotProduct(CameraForward, ToCharacter) > 0.f;

    /* 외적의 Z가 양수면 캐릭터가 화면 오른쪽에 있다. 10cm보다 조금 치우친 것은 가운데로 본다 */
    const bool bCharacterOnRight = FVector::CrossProduct(CameraForward, ToCharacter).Z > 10.f;

    SideSign = bCharacterInFront && bCharacterOnRight ? 1.f : -1.f;
    return true;
}

FRotator AROPActionCamera_Wire::CalculateRotation() const
{
    /* 도중에 대상이 사라지면 마지막 방향을 유지한다 */
    if (!GetTarget())
    {
        return GetActorRotation();
    }

    /* 대상이 발 앞까지 오면 카메라가 바닥으로 꺾이므로 숙이는 각도를 막는다 (원작에 없는 제한, 들개는 48도까지 숙였다) */
    constexpr float MinPitch = -25.f;

    FRotator LookRotation = (GetTarget()->GetActorLocation() - GetActorLocation()).Rotation();
    LookRotation.Pitch = FMath::Max(LookRotation.Pitch, MinPitch);
    return LookRotation;
}

FVector AROPActionCamera_Wire::CalculateOffset() const
{
    const float TargetDistance = GetTarget() ? FVector::Dist(GetOwnerCharacter()->GetActorLocation(), GetTarget()->GetActorLocation()) : 0.f;
    const float DistanceAlpha = FMath::Min(1.f, TargetDistance / FullSideDistance);
    const float SideAlpha = SideCurve.GetRichCurveConst()->Eval(GetCameraTime());

    return FVector(ForwardOffset, -SideOffset * SideAlpha * DistanceAlpha * SideSign, UpOffset);
}

float AROPActionCamera_Wire::CalculateFOVOffset() const
{
    return FOVOffset * FOVCurve.GetRichCurveConst()->Eval(GetCameraTime());
}
