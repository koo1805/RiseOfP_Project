// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_RootMotionScale.generated.h"

/*
 * 몽타주의 루트 모션 이동 배율 구간. 이 구간 동안 루트 모션의 이동량에 TranslationScale을 곱한다 (회전은 그대로).
 *
 * 이 노티파이는 값을 표시해 두는 자료일 뿐이고 스스로 아무것도 실행하지 않는다.
 * 이동 컴포넌트(UROPCharacterMovementComponent::UpdateAnimRootMotionTranslationScale)가 이동을 계산할 때마다
 * "지금 루트 모션을 내는 몽타주의 재생 위치가 이 구간 안인가"를 직접 보고 배율을 정한다.
 *
 * 시작 / 끝 콜백으로 배율을 켜고 끄지 않는 이유
 *  - 끊긴 몽타주는 블렌드 아웃 동안에도 노티파이를 실행한다. 이전 몽타주의 끝 콜백이 새 몽타주가 시작된 뒤에 불려
 *    새 몽타주의 배율을 되돌릴 수 있다.
 *  - 서버의 몽타주는 클라이언트 이동으로 진행된다. 재생 위치에서 바로 구하면 서버와 조작 중인 클라이언트가
 *    같은 이동에 같은 배율을 쓴다.
 *
 * 몽타주 타임라인에 직접 놓아야 한다 (시퀀스에 놓은 것은 보지 않는다).
 * 한 시각에 구간이 여러 개 겹치면 먼저 찾은 하나만 쓴다.
 *
 * 원작 대응 : LAnimNotifyState_RootMotionScaling { TranslationScale }
 */
UCLASS(Blueprintable, meta = (DisplayName = "Root Motion Scale (ROP)"))
class RISEOFP_API UROPAnimNotifyState_RootMotionScale : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_RootMotionScale();

public:
    virtual FString GetNotifyName_Implementation() const override;

    FORCEINLINE float GetTranslationScale() const { return TranslationScale; }

private:
    /* 루트 모션 이동량에 곱할 배율 */
    UPROPERTY(EditAnywhere, Category = "RootMotionScale", meta = (ClampMin = "0.0"))
    float TranslationScale = 1.f;
};
