// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_AnimPlayRate.generated.h"

struct FAnimMontageInstance;

/*
 * 구간 동안 몽타주 재생 속도를 바꾸는 노티파이 (원작 LAnimNotifyState_AnimPlayRate).
 *
 * 구간이 시작될 때 이 노티파이를 낸 몽타주 인스턴스의 재생 속도에 AnimRateScale을 곱하고,
 * 구간이 끝날 때 다시 나눠 되돌린다. 메시 전체나 액터의 시간 배율은 건드리지 않는다.
 *
 * 멀티플레이
 *  - 조작 중인 클라이언트와 서버 : 각자 같은 몽타주 시각에 이 노티파이가 실행되어 같은 배율이 걸린다.
 *  - 다른 클라이언트(시뮬레이티드 프록시) : 소유 액터에 ASC가 있으면 아무것도 하지 않는다.
 *    서버의 재생 속도가 ASC의 몽타주 복제 정보(RepAnimMontageInfo.PlayRate)로 내려와 적용되므로,
 *    여기서 또 곱하면 배율이 두 번 걸린다.
 *  - 구간과 배율은 몽타주 자산에 고정된 값이어야 한다. 실행 중에 달라지는 배율(공격 속도 버프 등)은
 *    이 노티파이로 처리하지 않는다.
 *
 * 같은 몽타주가 겹쳐 재생될 때(콤보 순환) 다른 인스턴스를 건드리지 않도록
 * 노티파이 컨텍스트의 몽타주 인스턴스 ID로 대상을 찾는다. 그래서 몽타주 타임라인에 놓아야 동작한다.
 *
 * 겹쳐 재생될 때 재생마다 시작 / 끝을 따로 받도록 NoMergeOnConcurrentPlay를 켠다 (생성자).
 * 엔진의 기본 동작은 같은 노티파이를 하나로 합치는 것이라, 이전 재생이 블렌드 아웃 중일 때 같은 몽타주를 다시 재생하면
 * 새 재생의 시작이 불리지 않아 배율이 걸리지 않는다. (2026-12-15 지연 로그 : 연속 대시에서 클라이언트만 1.0배로 재생되어 위치 보정이 이어졌다)
 */
UCLASS(Blueprintable, meta = (DisplayName = "Anim Play Rate (ROP)"))
class RISEOFP_API UROPAnimNotifyState_AnimPlayRate : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_AnimPlayRate();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 이 노티파이를 낸 몽타주 인스턴스. 적용 대상이 아니면 nullptr */
    FAnimMontageInstance* FindTargetMontageInstance(USkeletalMeshComponent* MeshComp, const FAnimNotifyEventReference& EventReference) const;

private:
    /* 구간 동안 재생 속도에 곱하는 배율 (원작 AnimRateScale) */
    UPROPERTY(EditAnywhere, Category = "AnimPlayRate", meta = (ClampMin = "0.01"))
    float AnimRateScale = 1.f;
};
