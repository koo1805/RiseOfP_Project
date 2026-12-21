// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include <GameplayTagContainer.h>
#include <AI/Defines/ROPAIEnums.h>
#include "ROPBTDecorator_CanAttack.generated.h"

/**
 * 공격 조건 검사: 반경, 각도, 개인/그룹 쿨타임 검사. 
 * 하나의 스킬이라도 통과되면 true를 반환. 
 * 0.2초 간격으로 계속하여 검사한다. 
 */

UCLASS()
class RISEOFP_API UROPBTDecorator_CanAttack : public UBTDecorator
{
	GENERATED_BODY()
public:
    UROPBTDecorator_CanAttack(const FObjectInitializer& ObjectInitializer);

    // 조건 검사 함수. 
    virtual bool CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const override;

    // 반복 실행. 
    virtual void TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
private:
    UPROPERTY(EditAnywhere, Category = "Skill")
    bool bCheckChosenSkill = false;

    // 몬스터 스킬 세트(AROPMonsterBase::SkillSet)의 어느 목록을 검사할지. 기본 Monster.SkillList.Normal
    UPROPERTY(EditAnywhere, Category = "Skill",
        meta = (Categories = "Monster.SkillList", EditCondition = "!bCheckChosenSkill", EditConditionHides))
    FGameplayTag ListTag;

    // BT에서 지정하는 쿨타임 관여 여부 설정
    UPROPERTY(EditAnywhere, Category = "Skill")
    bool bIsCheckGlobalCooltime = true;
};
