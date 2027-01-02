// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/ProjectileMovementComponent.h>
#include <Data/Projectile/ROPProjectileData.h>
#include "ROPProjectileMovementComponent.generated.h"

/*  투사체 이동 (속도 3단계, 추적)
    - StartMove를 부르기 전에는 움직이지 않음
    - 속도와 방향만 계산하고 실제 이동은 엔진 컴포넌트가 함
    - 벽 / 최대 거리 검사는 AROPProjectileBase가 함
*/
UCLASS()
class RISEOFP_API UROPProjectileMovementComponent : public UProjectileMovementComponent
{
	GENERATED_BODY()
	
public:
    UROPProjectileMovementComponent();

public:
    virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
    void StartMove(const FROPProjectileMoveInfo& InMoveInfo, AActor* InTarget);
    void StopMove();

    // 클라이언트 : 서버가 보낸 속도로만 움직임 (InterpComponent = 부드럽게 따라갈 이펙트)
    void StartClientMove(USceneComponent* InterpComponent, float InGravityScale);

private:
    // 출발 뒤 지난 시간으로 지금 속도 계산
    float CalculateSpeed() const;

    // 추적 구간이면 방향을 대상 쪽으로 돌림
    void UpdateChase(FVector& Direction, float DeltaTime);
    void EndChase(const TCHAR* Reason);

    // 투사체 -> 대상 (수평 이동이면 높이 제외)
    FVector GetVectorToTarget() const;

    // 중력으로 떨어지는 만큼 계산해서 대상에 맞는 위 각도 -> 닿을 수 없으면 false
    bool CalculateBallisticPitch(const FVector& ToTarget, double& OutPitch) const;

private:
    FROPProjectileMoveInfo MoveInfo;
    TWeakObjectPtr<AActor> MoveTarget;

    float ElapsedTime = 0.0f;
    uint8 bChaseEnded : 1 = false;
};
