// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "ROPBTService_UpdateCombatState.generated.h"

/**
 * 처음 스폰된 위치와 현재 위치를 판단. 
 * 원래 위치로 복귀하거나 재전투를 위한 서비스. 
 */

class AROPMonsterBase;

UCLASS()
class RISEOFP_API UROPBTService_UpdateCombatState : public UBTService
{
	GENERATED_BODY()
public:
    UROPBTService_UpdateCombatState(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

    /* 초기 대치 후 전투 전환 */
    void UpdateOpeningStandoff(AROPMonsterBase* Monster, UBlackboardComponent* BBComp) const;
private:
    /* 복귀 중단 거리 */
    float HomeAcceptanceRadius = 200.f;
    /* 재전투 거리 (복귀 거리에서 이 값을 뺀다.) */
    float ReCombatDistance = 1500.f;
    /* 재전투 시야 거리 */
    float ReCombatSightDistance = 1300.f;

    /* 오프닝 중단 거리 */
    UPROPERTY(EditAnywhere, Category = "Opening", meta = (EditCondition = "bEnableOpeningStandoff"))
    float OpeningBreakDistance = 700.f;

    /* 초기 대치 해제 높이 */
    UPROPERTY(EditAnywhere, Category = "Opening", meta = (EditCondition = "bEnableOpeningStandoff"))
    float OpeningBreakHeight = 200.f;
};
