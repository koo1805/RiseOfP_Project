// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_CamShake.generated.h"

class UCameraShakeBase;

/*
 * 카메라 흔들림 구간 (원작 LAnimNotifyState_CamShake 자리에 놓는다)
 *
 * 구간이 시작될 때 이 몽타주를 재생하는 캐릭터를 조작 중인 플레이어의 카메라에 흔들림을 한 번 건다.
 * 흔들림의 길이·세기는 흔들림 에셋(/Game/Blueprints/CombatBP/CameraShake/BP_Shake_*)이 갖고 있어서
 * 구간이 끝날 때는 아무것도 하지 않는다 (원작도 구간 길이와 흔들림 길이를 같게 둔다.
 * 예 : 장미검 손잡이 페이블 마무리 4.65초, 0.3초).
 *
 * 맞았을 때·막았을 때처럼 서버가 판정하는 순간의 흔들림은 이 노티파이가 아니라 GameplayCue 안에 넣는다
 * (BP_GC_Character_PerfectGuard 등). 이 노티파이는 "동작의 정해진 시각"에 거는 흔들림용이다.
 *
 * 노티파이는 상태를 갖지 않는다. 서버·다른 플레이어 화면·몬스터 몽타주에서는 아무 일도 하지 않는다
 * (몬스터 동작으로 주변 플레이어의 화면을 흔드는 것은 아직 없다).
 */
UCLASS(meta = (DisplayName = "Cam Shake (ROP)"))
class RISEOFP_API UROPAnimNotifyState_CamShake : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_CamShake();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

public:
    /* 걸 흔들림 (원작 CameraShake) */
    UPROPERTY(EditAnywhere, Category = "Camera")
    TSubclassOf<UCameraShakeBase> CameraShake;

    /* 흔들림 세기 배율 (원작에 없는 값, 1 = 에셋 값 그대로) */
    UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0.0"))
    float Scale = 1.f;
};
