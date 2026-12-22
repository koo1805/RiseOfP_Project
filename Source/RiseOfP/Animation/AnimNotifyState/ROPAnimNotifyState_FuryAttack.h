// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include "ROPAnimNotifyState_FuryAttack.generated.h"

class UNiagaraComponent;

/*
 * 퓨리 공격 예고 구간 (원작 LAnimNotifyState_FuryAttack 자리에 놓는다)
 *
 * 퓨리 공격(일반 가드·회피로 막을 수 없고 퍼펙트 가드만 되는 공격)이 닿기 전에 미리 알려 주는 연출.
 * 원작 몽타주에서는 타격 0.5 ~ 1.2초 전에 시작해 타격 무렵에 끝난다.
 *
 * 구간이 시작되면 : 몸 둘레 불씨 + 경고음 + 몸이 붉게 빛남
 * 구간이 끝나면   : 불씨 생성을 멈추고 붉은 빛을 끈다
 * 무엇을 보여 줄지는 노티파이가 아니라 UROPFxSettings(Project Settings > Game > RiseOfP FX)에 한 번만 지정한다 (원작 FXSystemDataBP와 같은 구조).
 * 에셋은 게임이 시작될 때 UROPFxSubsystem이 불러 두고, 노티파이는 받아 쓰기만 한다.
 *
 * 노티파이는 상태를 갖지 않는다. 불씨 컴포넌트는 몽타주 인스턴스 ID를 적은 태그로 다시 찾는다.
 * 순수 연출이라 복제하지 않고 몽타주가 재생되는 각 머신이 따로 처리한다. 데디케이티드 서버에서는 아무것도 하지 않는다.
 * 판정(가드 불가·회피 불가)은 이 노티파이와 무관하게 히트 데이터의 bFuryAttack이 정한다.
 */
UCLASS(meta = (DisplayName = "Fury Attack (ROP)"))
class RISEOFP_API UROPAnimNotifyState_FuryAttack : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_FuryAttack();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
    virtual FString GetNotifyName_Implementation() const override;

private:
    /* 이 재생이 띄운 불씨 컴포넌트를 구분하는 태그 */
    static FName MakeParticleTag(int32 MontageInstanceId);

    /* 이 메시에 붙은 불씨 컴포넌트 중 그 태그를 가진 것 */
    static UNiagaraComponent* FindParticle(const USkeletalMeshComponent* MeshComp, const FName& ParticleTag);

public:
    /* 경고음 크기 배율 (원작 FuryAttack_VolumeModifier, 값이 없던 것은 1) */
    UPROPERTY(EditAnywhere, Category = "FuryAttack", meta = (ClampMin = "0.0"))
    float VolumeModifier = 1.f;

    /* 원작 Enabled */
    UPROPERTY(EditAnywhere, Category = "FuryAttack")
    bool bEnabled = true;
};
