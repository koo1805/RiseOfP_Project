// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/SpringArmComponent.h>
#include "ROPSpringArmComponent.generated.h"

/*
 * 플레이어 카메라 스프링 암.
 * 몽타주 구간 동안 카메라 지연 속도를 잠깐 다른 값으로 바꾸는 요청을 받아 적용하고, 요청이 모두 끝나면 원래 값으로 돌린다.
 * (원작 LAnimNotifyState_ControlCameraLag : 페이블아츠 돌진 등에서 카메라가 캐릭터에 바짝 붙어 따라가게 함)
 *
 * 요청은 출처(몽타주 인스턴스 ID)별로 쌓이고 가장 나중 요청의 값을 쓴다.
 * 카메라는 조작 중인 머신에만 의미가 있으므로, 부르는 쪽(노티파이)이 조작 중인 폰일 때만 부른다. 복제하지 않는다.
 */
UCLASS(ClassGroup = (Camera), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPSpringArmComponent : public USpringArmComponent
{
    GENERATED_BODY()

public:
    UROPSpringArmComponent();

public:
    /* 카메라 지연 덮어쓰기 요청. 0 이하 값은 그 항목을 바꾸지 않는다 (원래 값 유지) */
    void PushLagOverride(int32 SourceId, float InCameraLagSpeed, float InCameraRotationLagSpeed);

    /* 그 출처의 요청 하나를 뺀다. 없으면 아무 일도 없다 */
    void PopLagOverride(int32 SourceId);

    /* 회전 지연 속도의 최소값. 덮어쓰기 요청보다 느리면 영향이 없고, 0이면 해제.
       타겟잠금 카메라가 대상을 뚫고 지나가 빨리 돌아야 할 때 컨트롤러가 매 프레임 넣는다 */
    void SetMinRotationLagSpeed(float InMinRotationLagSpeed);

private:
    /* 남은 요청 중 가장 나중 것과 최소 회전 속도를 적용, 아무 요청도 없으면 원래 값으로 */
    void RefreshLagOverride();

private:
    struct FLagOverride
    {
        int32 SourceId = INDEX_NONE;
        float CameraLagSpeed = 0.f;
        float CameraRotationLagSpeed = 0.f;
    };

    TArray<FLagOverride> LagOverrides;

    /* 회전 지연 속도 최소값 (0 = 없음) */
    float MinRotationLagSpeed = 0.f;

    /* 덮어쓰기 전 원래 값 (첫 요청이 올 때 기억) */
    bool bHasSavedLag = false;
    float SavedCameraLagSpeed = 0.f;
    float SavedCameraRotationLagSpeed = 0.f;
};
