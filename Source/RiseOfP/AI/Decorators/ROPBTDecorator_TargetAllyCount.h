// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_TargetAllyCount.generated.h"

/**
 * 대상 주변에 같은 대상을 노리는 다른 몬스터가 많으면 참 (여러 마리가 한 명에게 몰릴 때 일부가 물러나게).
 * 몇 마리부터인지는 이 몬스터의 스탯 테이블(DT_MonsterStats)의 PassiveAllyCount로 정한다. 0이면 항상 거짓.
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_TargetAllyCount : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_TargetAllyCount(const FObjectInitializer& ObjectInitializer);

    // 조건 검사 함수. 
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

    virtual FString GetStaticDescription() const override;

private:
    /* 대상 주변의 살아 있고 같은 대상을 노리는 몬스터 수 (자신 제외) */
    int32 CountAlliesNearTarget(const APawn& Self, const AActor& Target) const;

private:
    /* 대상 주변 검사 반지름 (cm) */
    UPROPERTY(EditAnywhere, Category = "TargetAllyCount")
    float CheckRadius = 300.f;

    /* 켜면 마지막으로 쉰 뒤에 스킬을 한 번이라도 썼을 때만 참 (쉬고 나서 공격도 못 하고 계속 쉬는 것을 막는다) */
    UPROPERTY(EditAnywhere, Category = "TargetAllyCount")
    bool bOnlyAfterSkill = false;
};
