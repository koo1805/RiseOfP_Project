// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Looping.h"
#include "ROPGameplayCueNotify_LoopingFx.generated.h"

/* 붙인 FX 하나에 넣을 나이아가라 User 실수 값 */
USTRUCT(BlueprintType)
struct FROPCueNiagaraFloatParameter
{
    GENERATED_BODY()

public:
    /* 이 소켓(본)에 붙은 FX에만 넣는다. 비우면 모든 지속 FX에 넣는다 */
    UPROPERTY(EditDefaultsOnly, Category = "GameplayCue")
    FName AttachSocketName = NAME_None;

    /* 나이아가라 User 변수 이름 ("User." 없이) */
    UPROPERTY(EditDefaultsOnly, Category = "GameplayCue")
    FName ParameterName = NAME_None;

    UPROPERTY(EditDefaultsOnly, Category = "GameplayCue")
    float Value = 0.f;
};

/*  지속 FX Cue (버프처럼 GE가 유지되는 동안 켜지는 연출)

    엔진 AGameplayCueNotify_Looping 그대로 (붙일 소켓 / 켜질 때·꺼질 때 FX는 엔진 속성 Looping Effects 등에 지정) 에
    "붙인 FX마다 나이아가라 User 값 넣기"만 더한 것.
    같은 시스템을 여러 본에 붙이면서 본마다 다른 값을 줘야 할 때 쓴다 (예: 스태미나 버프 = 오른손 / 전완 / 상완에 Part 0 / 1 / 2)
    - Cue 매니저는 블루프린트 Cue만 찾으므로 이 클래스를 부모로 한 BP를 콘텐츠(/Game/Blueprints/GameplayCueBP)에 둔다
 */
UCLASS()
class RISEOFP_API AROPGameplayCueNotify_LoopingFx : public AGameplayCueNotify_Looping
{
    GENERATED_BODY()

protected:
    virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;

protected:
    /* 지속 FX(Looping Effects의 파티클)에 넣을 나이아가라 User 값 */
    UPROPERTY(EditDefaultsOnly, Category = "GCN Looping Effects (While Active)")
    TArray<FROPCueNiagaraFloatParameter> LoopingNiagaraFloatParameters;

private:
    /* 방금 켜진 지속 FX들에 LoopingNiagaraFloatParameters를 넣는다 */
    void ApplyLoopingNiagaraParameters();
};
