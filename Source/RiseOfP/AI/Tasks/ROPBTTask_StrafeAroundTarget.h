// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include <AI/Tasks/ROPBTTask_MoveToWithMontage.h>
#include <TimerManager.h>
#include "ROPBTTask_StrafeAroundTarget.generated.h"
/**
 * 
 */
UCLASS()
class RISEOFP_API UROPBTTask_StrafeAroundTarget : public UBTTaskNode
{
	GENERATED_BODY()
public:
    UROPBTTask_StrafeAroundTarget(const FObjectInitializer& ObjectInitializer);

private:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult) override;
private:
    /* 재생할 몽타주 (MoveMontage가 우선, 없으면 ActionName으로 액션 그룹에서 찾음) */
    UAnimMontage* ResolveMontage(const ACharacter* Character) const;

    // 몽타주 정지
    void StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const;

private:
    // 우측이동 몽타주
    UPROPERTY(EditAnywhere, Category = "Montage")
    TObjectPtr<UAnimMontage> RightMovingMontage;

    // 좌측이동 몽타주
    UPROPERTY(EditAnywhere, Category = "Montage")
    TObjectPtr<UAnimMontage> LeftMovingMontage;

    // 후방이동 몽타주
    UPROPERTY(EditAnywhere, Category = "Montage")
    TObjectPtr<UAnimMontage> BackMovingMontage;

    // 선택한 몽타주
    UPROPERTY(Transient)
    TObjectPtr<UAnimMontage> SelectMontage;

    /* 몽타주 재생 속도 (루트 모션 이동 속도도 같은 비율로 바뀜) */
    UPROPERTY(EditAnywhere, Category = "Montage", meta = (ClampMin = "0.1"))
    float PlayRate = 1.0f;

    /* 이동이 끝날 때 몽타주 블렌드 아웃 시간 (음수면 몽타주의 블렌드 아웃 설정 사용) */
    UPROPERTY(EditAnywhere, Category = "Montage")
    float StopBlendOutTime = 0.2f;

    FTimerHandle TimeHandle;

    // 몽타주 몇 초 틀건지. 
    UPROPERTY(EditAnywhere, Category = "Strafe", meta = (ClampMin = "0.1"))
    float PlayTime = 2.0f;
};
