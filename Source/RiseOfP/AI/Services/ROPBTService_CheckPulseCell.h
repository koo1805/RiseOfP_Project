// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTService.h"
#include "ROPBTService_CheckPulseCell.generated.h"

/**
 * 플레이어가 펄스전지를 먹었는지 확인하는 서비스. 
 * 
 * 타깃 액터에 State.Action.Item.PulseCell가 부여되면
 * 몬스터가 기습공격 할 수 있는 State.Monster.Pulse를 부여한다. 
 */
UCLASS()
class RISEOFP_API UROPBTService_CheckPulseCell : public UBTService
{
	GENERATED_BODY()
public:
    UROPBTService_CheckPulseCell(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;

    // 서비스 비활성화시 감지 기록, Pulse 상태 초기화. 
    virtual void OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
private:
    // 감지 후 대응 가능 시간
    UPROPERTY(EditAnywhere, Category = "Pulse")
    float PulseDuration = 5.f;

    // 이전 틱의 펄스전지 사용 여부
    bool bWasUsingPulseCell = false;

    // 멀티플레이 타깃 변경 확인용
    TWeakObjectPtr<AActor> PreviousTarget;
};
