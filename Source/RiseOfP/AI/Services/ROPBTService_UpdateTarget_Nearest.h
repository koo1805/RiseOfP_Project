// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AI/Services/ROPBTService_UpdateTarget.h>
#include "ROPBTService_UpdateTarget_Nearest.generated.h"

/**
 * 대상 갱신 서비스 - 가장 가까운 캐릭터
 *
 * 감지 중인 캐릭터 중 가장 가까운 캐릭터를 대상으로 한다.
 * 지금 대상보다 SwitchDistanceMargin 이상 더 가까운 캐릭터가 있을 때만 바꾼다 (두 명 사이에서 계속 바뀌지 않게).
 */
UCLASS(DisplayName = "Update Target - Nearest (ROP)")
class RISEOFP_API UROPBTService_UpdateTarget_Nearest : public UROPBTService_UpdateTarget
{
	GENERATED_BODY()

public:
    UROPBTService_UpdateTarget_Nearest(const FObjectInitializer& ObjectInitializer);

protected:
    virtual AActor* SelectTarget(const AROPAIController& AIController, const APawn& OwnerPawn,
        const TArray<TObjectPtr<AROPCharacterBase>>& Candidates, AActor* CurrentTarget) const override;

private:
    /* 지금 대상보다 이만큼(cm) 더 가까워야 대상을 바꾼다 */
    UPROPERTY(EditAnywhere, Category = "Target", meta = (ClampMin = "0"))
    float SwitchDistanceMargin;
};
