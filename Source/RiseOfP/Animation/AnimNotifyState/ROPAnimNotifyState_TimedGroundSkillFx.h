// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Chaos/ChaosEngineInterface.h>
#include "ROPAnimNotifyState_TimedGroundSkillFx.generated.h"

class UNiagaraComponent;
class UNiagaraSystem;

/* 원작 FXList 항목: 바닥 표면 하나에 나이아가라 하나 + User 파라미터 덮어쓰기 */
USTRUCT(BlueprintType)
struct FROPGroundSkillFx
{
    GENERATED_BODY()

    /* 원작 ELPhysicalSurfaceType (프로젝트 표면 타입과 같은 번호: 7 snow, 28 bloodpool ...) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    TEnumAsByte<EPhysicalSurface> PhysicalSurface = SurfaceType_Default;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    TObjectPtr<UNiagaraSystem> Niagara;

    /* 나이아가라 User 파라미터 ("User." 없이) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    TMap<FName, float> ScalarParameters;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    TMap<FName, FVector2D> Vector2Parameters;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    TMap<FName, FVector> Vector3Parameters;
};

/*
 * 바닥 재질별 구간 FX. 원작 LAnimNotify_PlayTimedGroundSkillFx(이름과 달리 노티파이 스테이트) 대응.
 * 시작할 때 소켓 아래로 트레이스(바닥 = ROPSurfaceSettings.GroundTraceChannel, 유체 판 = FluidTraceChannel, 발소리 노티파이와 같은
 * 규칙)해 표면 타입을 얻고, FXList에서 그 표면의 나이아가라를 바닥 지점에 만든다. 맞는 항목이 없으면 아무것도 만들지 않는다.
 * 끝나면 Deactivate(남은 파티클은 수명대로 사라짐).
 * 원작 로직(C++)은 없어서 아래는 필드 이름으로 추정한 동작이다:
 *  - bApplyOffsetAfterFindGround: 켜지면 바닥을 찾은 뒤 Offset을 더하고, 꺼지면 Offset을 더한 자리에서 바닥을 찾는다.
 *  - bUseAbsoluteRotation: 켜지면 FX 회전 = Offset 회전(월드), Offset 이동은 캐릭터(메시 컴포넌트) 방향의 yaw 기준.
 *    꺼지면 소켓 회전 기준.
 *  - bRealTimeGround: 구간 동안 매 틱 소켓 아래 바닥을 다시 찾아 FX를 따라가게 한다.
 * 원작의 소리 필드(SoundList, FadeIn/Out, VolumeModifier)는 아직 옮기지 않았다.
 */
UCLASS(Blueprintable, meta = (DisplayName = "Timed Ground Skill Fx (ROP)"))
class RISEOFP_API UROPAnimNotifyState_TimedGroundSkillFx : public UAnimNotifyState
{
    GENERATED_BODY()

public:
    UROPAnimNotifyState_TimedGroundSkillFx();

    virtual FString GetNotifyName_Implementation() const override;
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyTick(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float FrameDeltaTime, const FAnimNotifyEventReference& EventReference) override;
    virtual void NotifyEnd(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    TArray<FROPGroundSkillFx> FXList;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    FName SocketName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    FTransform Offset;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    bool bUseAbsoluteRotation = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    bool bApplyOffsetAfterFindGround = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    bool bRealTimeGround = false;

    /* 원작 Enabled */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx")
    bool bEnabled = true;

    /* 소켓 위·아래로 바닥을 찾는 거리 (원작 값 모름) */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx|Trace")
    float TraceUp = 100.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx|Trace")
    float TraceDown = 400.f;

    /* 에디터 미리보기 창(바닥 콜리전 없음)에서 보여 줄 표면. Default면 미리보기에서는 재생하지 않는다 */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx|Trace")
    TEnumAsByte<EPhysicalSurface> PreviewSurface = SurfaceType_Default;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GroundFx|Trace")
    bool bDrawDebug = false;

private:
    /* 바닥 지점·표면을 찾는다. 못 찾으면 false */
    bool FindGround(const USkeletalMeshComponent* MeshComp, FVector& OutLocation, FQuat& OutRotation, EPhysicalSurface& OutSurface) const;

    mutable TMap<TWeakObjectPtr<USkeletalMeshComponent>, TArray<TWeakObjectPtr<UNiagaraComponent>>> Active;
};
