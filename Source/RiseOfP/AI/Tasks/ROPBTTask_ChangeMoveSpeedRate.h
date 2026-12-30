// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_ChangeMoveSpeedRate.generated.h"

/** 이동속도 배율 후보 중 하나를 균등하게 선택해 적용한다. */
UCLASS()
class RISEOFP_API UROPBTTask_ChangeMoveSpeedRate : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UROPBTTask_ChangeMoveSpeedRate(const FObjectInitializer& ObjectInitializer);

private:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const override;

    /** 값 하나는 고정 배율, 1.0은 기본 속도 복원. 같은 값을 반복하면 선택 확률이 높아진다. */
    UPROPERTY(EditAnywhere, Category = "MoveSpeed", meta = (ClampMin = "0.1"))
    TArray<float> Rates = { 1.f };
};
