// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "ROPBTTask_PlayOpening.generated.h"

/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTTask_PlayOpening : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_PlayOpening(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;

private:
    /* 재생할 몽타주 (MoveMontage가 우선, 없으면 ActionName으로 액션 그룹에서 찾음) */
    UAnimMontage* ResolveMontage(const ACharacter* Character) const;

    /* 이동 몽타주를 멈춘다 (이 태스크가 지정한 몽타주가 재생 중일 때만) */
    void StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const;

private:
    // 오프닝 시 재생할 몽타주 
    UPROPERTY(EditAnywhere, Category = "Montage")
    //TObjectPtr<UAnimMontage> OpeningMontage;
    TArray<TObjectPtr<UAnimMontage>>OpeningMontage;

    /* MoveMontage가 비어 있을 때 액션 그룹에서 찾을 동작 이름 */
    UPROPERTY(EditAnywhere, Category = "Montage")
    FName ActionName;

    /* 몽타주 재생 속도 (루트 모션 이동 속도도 같은 비율로 바뀜) */
    UPROPERTY(EditAnywhere, Category = "Montage", meta = (ClampMin = "0.1"))
    float PlayRate;

    /* 이동이 끝날 때 몽타주 블렌드 아웃 시간 (음수면 몽타주의 블렌드 아웃 설정 사용) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    float StopBlendOutTime;

};
