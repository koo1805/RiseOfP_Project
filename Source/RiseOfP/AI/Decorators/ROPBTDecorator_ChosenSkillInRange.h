// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_ChosenSkillInRange.generated.h"

/**
 * 선선택된 스킬의 사거리 및 각도 조건을 검사한다.
 * 기존 InTargetRange는 BT에서 직접 설정한 고정 거리와 각도를 기준으로 검사한다.
 * ChosenSkillInRange는 현재 선선택된 스킬 데이터의 거리와 각도를 기준으로 검사한다.
 *
 * 최소 거리, 최대 거리, 각도 조건을 개별적으로 활성화하거나
 * 검사 결과를 반전하여 접근 이동, 회전, 스킬 재선택 분기에 사용한다.
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_ChosenSkillInRange : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_ChosenSkillInRange();

private:
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

    UPROPERTY(EditAnywhere, Category = "Range")
    bool bCheckMinDistance = true;

    UPROPERTY(EditAnywhere, Category = "Range")
    bool bCheckMaxDistance = true;

    UPROPERTY(EditAnywhere, Category = "Range")
    bool bCheckAngle = true;

    /** 선택된 스킬과 대상이 유효할 때만 판정을 반전한다. */
    UPROPERTY(EditAnywhere, Category = "Range")
    bool bInvertMatch = false;
};
