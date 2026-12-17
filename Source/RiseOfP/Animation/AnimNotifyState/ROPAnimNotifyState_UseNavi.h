// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Animation/Defines/ROPAnimEnums.h>
#include "ROPAnimNotifyState_UseNavi.generated.h"

/**
 * 원작 LAnimNotifyState_UseNavi : 구간 동안 서버에서 몬스터를 내비 이동시킨다.
 * 같은 구간에 엔진 DisableRootMotion 노티파이가 있어야 이동이 적용된다 (루트 모션이 켜져 있으면 무시됨).
 *
 * 원작 필드 (이름·값만 남아 있고 로직은 없어 의미는 값 분포로 추정, 2026-12-16):
 *  - MoveSpeed      : 이동 속도 (cm/s). 0이면 MoveSpeedRate를 쓴다
 *  - MoveSpeedRate  : 기본 걷기 속도의 배율 (원작은 0을 일부러 적어 둔 경우가 많아 기본값 1로 추정). 음수는 크기만 쓴다
 *                     MoveSpeed·MoveSpeedRate가 둘 다 0 = 이동 없이 회전만
 *  - TurnSpeed      : 회전 속도 (도/초). 0이면 몬스터 원래 회전 속도
 *  - RadiusRange    : 도착 반경
 *  - TargetType     : 이동 기준점 (대상 / 자신)
 *  - TargetOffset   : 기준점에서의 오프셋, 시작할 때 몬스터 방향 기준 (자신 + X -200 = 뒤로 2 m)
 *  - DirectionType  : 이동 중 바라볼 곳 (이동 방향 / 대상)
 *  - MovableTargetCheck : 대상이 움직이면 따라갈지. false면 시작할 때의 지점으로 간다 (오프셋이 있어도 고정 지점)
 *  - Enabled        : 원작에서 꺼 둔 노티파이
 *  - ArriveSkillCodeName : 원작 값만 보관 (다음 스킬은 연결 구간이 넘긴다)
 */
UCLASS(meta = (DisplayName = "Use Navi (ROP)"))
class RISEOFP_API UROPAnimNotifyState_UseNavi : public UAnimNotifyState
{
	GENERATED_BODY()

public:
    UROPAnimNotifyState_UseNavi();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

private:
    UPROPERTY(EditAnywhere, Category = "Stat")
    bool bEnabled = true;

    UPROPERTY(EditAnywhere, Category = "Stat")
    float MoveSpeed = 0.f;

    UPROPERTY(EditAnywhere, Category = "Stat")
    float MoveSpeedRate = 1.f;

    UPROPERTY(EditAnywhere, Category = "Stat")
    float TurnSpeed = 0.f;

    UPROPERTY(EditAnywhere, Category = "Stat")
    float RadiusRange = 0.f;

    UPROPERTY(EditAnywhere, Category = "Target")
    EROPAINaviTargetType TargetType = EROPAINaviTargetType::Target;

    UPROPERTY(EditAnywhere, Category = "Target")
    FVector TargetOffset = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, Category = "Target")
    EROPAINaviDirectionType DirectionType = EROPAINaviDirectionType::MoveDirection;

    UPROPERTY(EditAnywhere, Category = "Target")
    bool bMovableTargetCheck = true;

    UPROPERTY(EditAnywhere, Category = "Stat")
    FName ArriveSkillCodeName;
};
