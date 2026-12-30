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
struct FROPDamageEvent;

UCLASS()
class RISEOFP_API UROPBTService_UpdateCombatState : public UBTService
{
	GENERATED_BODY()
public:
    UROPBTService_UpdateCombatState(const FObjectInitializer& ObjectInitializer);

protected:
    /* 서비스 활성화 시 서버의 피해 이벤트 구독 */
    virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

    /* 서비스 종료 시 피해 이벤트 구독 해제 */
    virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;

    /* 피격 시 공격자를 인식하고 비전투·복귀 상태에서 전투로 전환 */
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

    /* 초기 대치 후 전투 전환 */
    void UpdateOpeningStandoff(AROPMonsterBase* Monster, UBlackboardComponent* BBComp) const;

private:
    /* 비전투 또는 복귀 중 실제 피해를 준 플레이어를 전투 대상으로 인식한다. */
    UPROPERTY(EditAnywhere, Category = "Target")
    bool bReactToPlayerDamage = false;

    void HandlePlayerDamage(const FROPDamageEvent& Event, TWeakObjectPtr<UBehaviorTreeComponent> Tree);
    FDelegateHandle DamageHandle;

    /* 복귀 중단 거리 */
    float HomeAcceptanceRadius = 200.f;
    /* 재전투 거리 (복귀 거리에서 이 값을 뺀다.) */
    float ReCombatDistance = 1500.f;
    /* 재전투 시야 거리 */
    float ReCombatSightDistance = 1300.f;

    /* 기본 복귀 거리를 넘어도 전투를 유지할 수 있는 몬스터와 타겟 사이의 최대 거리(cm). */
    UPROPERTY(EditAnywhere, Category = "Return", meta = (ClampMin = "0", Units = "cm"))
    float KeepCombatRadius = 0.f;

    /* 홈 기준 기본 복귀 거리에 추가로 허용하는 거리(cm). 0이면 기본 복귀 거리에서 바로 복귀한다. */
    UPROPERTY(EditAnywhere, Category = "Return", meta = (ClampMin = "0", Units = "cm"))
    float MaxReturnExtension = 0.f;


    /* 오프닝 중단 거리 */
    UPROPERTY(EditAnywhere, Category = "Opening", meta = (EditCondition = "bEnableOpeningStandoff"))
    float OpeningBreakDistance = 700.f;

    /* 초기 대치 해제 높이 */
    UPROPERTY(EditAnywhere, Category = "Opening", meta = (EditCondition = "bEnableOpeningStandoff"))
    float OpeningBreakHeight = 200.f;
};
