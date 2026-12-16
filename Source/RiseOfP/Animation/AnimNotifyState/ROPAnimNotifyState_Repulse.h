// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Animation/AnimNotifies/AnimNotifyState.h>
#include <Engine/EngineTypes.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include "ROPAnimNotifyState_Repulse.generated.h"

/*  벽 튕김 검사 구간 노티파이
    
    휘두르는 순간 무기 소켓 사이(TraceStartSocket -> TraceEndSocket)를 지형 채널로 짧게 검사해서
    벽/지형에 닿아 있으면 공격자를 튕기게 하는 구간

    지금은 속성만 있고 동작은 없음 (노티파이 가져오기에서 원작 값을 옮겨 두기 위함)
    실제 검사(서버)와 튕김 이벤트는 추후 벽 튕김에서 추가
    - 튕김 방향 / 경직 길이 / 무시 여부 : 히트 데이터 행 (_repulse_direction / _repulse_duration / _ignore_repulse_env)
    - 판정 구간 자체의 튕김 검사       : Weapon Hit Check의 bEnableRepulse (원작은 이 노티파이가 있으면 대부분 false)
 */
UCLASS(meta = (DisplayName = "Repulse (ROP)"))
class RISEOFP_API UROPAnimNotifyState_Repulse : public UAnimNotifyState
{
	GENERATED_BODY()
	
public:
    UROPAnimNotifyState_Repulse();

public:
    // 타임라인 표시 이름
    virtual FString GetNotifyName_Implementation() const override;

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

    // 튕길 때 쓸 표면 종류 (Material) -> Default면 맞은 표면 사용
    UPROPERTY(EditAnywhere, Category = "Repulse")
    TEnumAsByte<EPhysicalSurface> Material = SurfaceType_Default;
};
