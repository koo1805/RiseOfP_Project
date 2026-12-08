// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotify_PlaySound.h>
#include "ROPAnimNotify_PlaySound.generated.h"

/**
 * 소리 재생 노티파이 (엔진 Play Sound + 두 가지 조건)
 *
 * 1. 끊긴 몽타주의 소리 막기 (bSkipWhenMontageBlendingOut)
 *    엔진은 다른 몽타주에 끊긴 몽타주도 블렌드 아웃 동안 계속 재생하고 그 사이의 노티파이를 실행한다.
 *    콤보로 다음 동작에 넘어간 뒤 이전 동작의 소리가 늦게 들리던 문제 -> 이 노티파이의 몽타주가 블렌드 아웃 중이면 재생하지 않는다.
 *    (몽타주 타임라인에 놓인 노티파이만 판단할 수 있다. 시퀀스에 놓이면 조건 없이 재생)
 *
 * 2. 같은 소리 반복 제한 (EventName, LeaveDelay)
 *    원작 전용 LAnimNotify_PlaySound의 EventName / LeaveDelay를 옮긴 것. 원작 동작은 코드가 없어 추정 :
 *    같은 메시에서 같은 EventName을 LeaveDelay초 안에 다시 내지 않는다 (걷기 반복마다 그르렁거리던 문제).
 *    EventName이 비어 있으면 제한 없음.
 */
UCLASS(DisplayName = "Play Sound (ROP)")
class RISEOFP_API UROPAnimNotify_PlaySound : public UAnimNotify_PlaySound
{
    GENERATED_BODY()

public:
    UROPAnimNotify_PlaySound();

    virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

private:
    /* 이 노티파이의 몽타주가 블렌드 아웃(끊김) 중인지 */
    static bool IsMontageBlendingOut(const USkeletalMeshComponent* MeshComp, const FAnimNotifyEventReference& EventReference);

    /* EventName 반복 제한 : 재생해도 되면 true (재생 시각을 기록한다) */
    bool PassLeaveDelay(const USkeletalMeshComponent* MeshComp) const;

public:
    /* 끊긴(블렌드 아웃 중인) 몽타주에서는 재생하지 않는다 */
    UPROPERTY(EditAnywhere, Category = "AnimNotify")
    bool bSkipWhenMontageBlendingOut = true;

    /* 반복 제한 이름 (원작 LAnimNotify_PlaySound.EventName). 비우면 제한 없음 */
    UPROPERTY(EditAnywhere, Category = "AnimNotify")
    FName EventName;

    /* 같은 EventName을 다시 낼 수 있을 때까지의 시간(초) (원작 LeaveDelay) */
    UPROPERTY(EditAnywhere, Category = "AnimNotify", meta = (ClampMin = "0"))
    float LeaveDelay = 0.f;
};
