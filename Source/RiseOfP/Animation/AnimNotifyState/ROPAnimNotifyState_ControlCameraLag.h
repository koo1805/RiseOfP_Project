// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_ControlCameraLag.generated.h"

class UROPSpringArmComponent;

/*
 * 카메라 지연 조절 구간 (원작 LAnimNotifyState_ControlCameraLag 자리에 놓는다)
 *
 * 구간 동안 플레이어 카메라 스프링 암의 지연 속도를 바꾼다. 값이 클수록 카메라가 캐릭터를 빨리 따라간다.
 * (원작 장미검 페이블 1~3타 : 이동 20 · 회전 15, 평소 3 / 그 밖의 원작 사용처는 대부분 50 · 10)
 *
 * 노티파이는 상태를 갖지 않는다. 소유 폰이 조작 중일 때만 UROPSpringArmComponent에 요청 / 해제를 알리고,
 * 값의 저장·복구는 스프링 암이 몽타주 인스턴스 ID로 짝지어 한다.
 * 서버·다른 플레이어 화면·몬스터 몽타주에서는 아무 일도 하지 않는다.
 */
UCLASS(meta = (DisplayName = "Control Camera Lag (ROP)"))
class RISEOFP_API UROPAnimNotifyState_ControlCameraLag : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_ControlCameraLag();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 카메라 위치 지연 속도 (0 이하 = 바꾸지 않음) */
    UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0"))
    float CameraLagSpeed = 50.f;

    /* 카메라 회전 지연 속도 (0 이하 = 바꾸지 않음) */
    UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0"))
    float CameraRotationLagSpeed = 10.f;

private:
    /* 조작 중인 폰의 스프링 암. 아니면 nullptr */
    static UROPSpringArmComponent* GetLocalSpringArm(const USkeletalMeshComponent* MeshComp);
};
