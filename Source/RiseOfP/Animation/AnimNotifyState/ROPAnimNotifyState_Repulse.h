// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Engine/EngineTypes.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include "ROPAnimNotifyState_Repulse.generated.h"

/*  벽 튕김 검사 노티파이

    구간이 시작되면 서버의 공격 판정 태스크(UROPAbilityTask_HitTrace)에 알리고, 태스크가 CheckDuration 동안
    무기 소켓 사이(TraceStartSocket -> TraceEndSocket)가 지나간 자리를 검사 -> 벽/소품에 닿으면 튕김 (바닥은 제외)

    - 검사 채널 : TargetOcclusion (캐릭터는 무시, 지형/벽/소품만)
    - 소켓이 비어 있으면 : 시작 = AttachPoint_Handle(날 뿌리), 끝 = Weapon_Repulse(날 중간) -> 끝 소켓은 원작 값이 비어 있어 추정
    - 공격마다 튕길지 여부 : 이 노티파이를 배치했는지로 정함 (히트 데이터 bIgnoreRepulseEnv는 쓰지 않음)
    - 디버그 : ROP.Debug.HitTrace 1 이상 (빨강 = 닿음, 하늘색 = 안 닿음)
 */
UCLASS(meta = (DisplayName = "Repulse (ROP)"))
class RISEOFP_API UROPAnimNotifyState_Repulse : public UAnimNotifyState
{
	GENERATED_BODY()
	
public:
    UROPAnimNotifyState_Repulse();

public:
    virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration, const FAnimNotifyEventReference& EventReference) override;

    // 타임라인 표시 이름
    virtual FString GetNotifyName_Implementation() const override;

public:
    // 무기 소켓 두 개의 월드 위치 (날 메시 -> 손잡이 메시 순으로 찾음), 무기나 소켓이 없으면 false
    bool GetTracePoints(const AActor* Owner, FVector& OutStart, FVector& OutEnd) const;

    // 두 점 사이가 벽/지형/소품에 닿는지 (보이지 않는 콜리전은 제외)
    bool TraceObject(const AActor* Owner, const FVector& Start, const FVector& End, FHitResult& OutHit) const;

public:
    // 어느 손의 무기인지
    UPROPERTY(EditAnywhere, Category = "Repulse")
    EROPWeaponAttachPoint WeaponAttachPoint = EROPWeaponAttachPoint::Right;

    // 검사 Trace 시작 소켓 (무기 메시 소켓)
    UPROPERTY(EditAnywhere, Category = "Repulse")
    FName TraceStartSocket;
    
    // 검사 Trace 끝 소켓 (무기 메시 소켓)
    UPROPERTY(EditAnywhere, Category = "Repulse")
    FName TraceEndSocket;

    // 검사 Trace 크기
    UPROPERTY(EditAnywhere, Category = "Repulse", meta = (ClampMin = "0"))
    float TraceSphereRadius = 1.0f;

    // 최소 검사 시간 (초) : 구간 시작부터 매 틱 날이 지나간 자리를 검사, 이 시간이 지나도 공격 판정이 열려 있으면 계속
    UPROPERTY(EditAnywhere, Category = "Repulse", meta = (ClampMin = "0"))
    float CheckDuration = 0.1f;

    // 튕길 때 쓸 표면 종류 (Material) -> Default면 맞은 표면 사용
    UPROPERTY(EditAnywhere, Category = "Repulse")
    TEnumAsByte<EPhysicalSurface> Material = SurfaceType_Default;
};
