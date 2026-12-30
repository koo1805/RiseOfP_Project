// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Camera/ROPActionCamera.h>
#include <Curves/CurveFloat.h>
#include "ROPActionCamera_Wire.generated.h"

/**
 * 퍼펫 스트링 연출 카메라 (원작 CWBP_WireActionPulling / CWBP_WireActionFollowing)
 *
 * 줄에 걸린 대상을 바라보면서 옆으로 빠지고 화각을 좁힌다.
 * 기본값은 끌어오기(Pulling)의 원작 값이다. 대상에게 날아가기는 블루프린트에서 숫자만 바꿔 쓴다.
 */
UCLASS()
class RISEOFP_API AROPActionCamera_Wire : public AROPActionCamera
{
    GENERATED_BODY()

#pragma region[Override]
public:
    AROPActionCamera_Wire();

protected:
    virtual bool OnStartCamera(const FMinimalViewInfo& StartView) override;
    virtual FRotator CalculateRotation() const override;
    virtual FVector CalculateOffset() const override;
    virtual float CalculateFOVOffset() const override;
#pragma endregion

#pragma region[Member Variables]
protected:
    /* 앞으로 / 옆으로 / 위로 옮기는 거리 (cm) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire")
    float ForwardOffset = 100.f;

    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire")
    float SideOffset = 65.f;

    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire")
    float UpOffset = -15.f;

    /* 아래로 숙이는 각도의 한도 (도). 대상이 발 앞까지 오면 카메라가 바닥으로 꺾이므로 막는다 (원작에 없는 제한) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire", meta = (ClampMin = "-89", ClampMax = "0"))
    float MinPitch = -25.f;

    /* 대상이 이 거리(cm)보다 가까우면 가까운 만큼 옆으로 덜 빠진다 */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire", meta = (ClampMin = "1"))
    float FullSideDistance = 500.f;

    /* 옆으로 빠지는 정도 (0 ~ 1, 가로축 = 켜진 뒤 지난 시간) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire")
    FRuntimeFloatCurve SideCurve;

    /* 화각에 더하는 값(도)과 그 정도 (0 ~ 1) */
    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire")
    float FOVOffset = -10.f;

    UPROPERTY(EditDefaultsOnly, Category = "ActionCamera|Wire")
    FRuntimeFloatCurve FOVCurve;

private:
    /* 옆으로 빠지는 방향. 캐릭터가 이미 화면에서 치우쳐 있던 쪽으로 더 치우치게 한다 (1 = 카메라가 왼쪽으로, -1 = 오른쪽으로) */
    float SideSign = -1.f;
#pragma endregion
};
