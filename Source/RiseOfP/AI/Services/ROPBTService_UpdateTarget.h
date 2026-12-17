// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <BehaviorTree/Services/BTService_BlackboardBase.h>
#include "ROPBTService_UpdateTarget.generated.h"

class AROPAIController;
class AROPCharacterBase;

/**
 * 대상 갱신 서비스 베이스
 *
 * 붙은 노드가 실행 중인 동안 일정 간격으로, 컨트롤러가 감지 중인 캐릭터 목록(GetCandidateCharacters)에서
 * SelectTarget()으로 대상을 골라 블랙보드 키(기본 TargetActor)에 넣는다.
 * 쓰러진(기절·사망) 캐릭터는 후보에서 뺀다. 지금 대상이 쓰러지면 다른 후보로 바꾸고, 후보가 없으면 키를 비운다.
 * 대상 선정 규칙은 자식 클래스가 SelectTarget()을 재정의해 정한다 (예: 가장 가까운 캐릭터).
 */
UCLASS(Abstract)
class RISEOFP_API UROPBTService_UpdateTarget : public UBTService_BlackboardBase
{
	GENERATED_BODY()

public:
    UROPBTService_UpdateTarget(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

    /**
     * 후보 중 대상을 고른다. nullptr이면 이번에는 고르지 않음(bClearWhenNoTarget에 따라 키를 비움).
     * Candidates는 감지 중인 캐릭터 중 유효하고 쓰러지지 않은 캐릭터만이고 비어 있지 않다.
     * CurrentTarget은 지금 대상(쓰러졌으면 nullptr로 넘어온다).
     */
    virtual AActor* SelectTarget(const AROPAIController& AIController, const APawn& OwnerPawn,
        const TArray<TObjectPtr<AROPCharacterBase>>& Candidates, AActor* CurrentTarget) const PURE_VIRTUAL(UROPBTService_UpdateTarget::SelectTarget, return nullptr;);

private:
    void UpdateTarget(UBehaviorTreeComponent& OwnerComp) const;

    /* 등장 대기 중인 몬스터를 깨운다 (Event.AI.Opening.Wake, 몬스터 ASC) */
    static void SendWakeEvent(const APawn& OwnerPawn, AActor* NewTarget);

private:
    /* 고를 대상이 없을 때(감지된 캐릭터가 없음 등) 키를 비울지. 끄면 마지막 대상을 계속 쫓는다. */
    UPROPERTY(EditAnywhere, Category = "Target")
    uint8 bClearWhenNoTarget : 1;
};
