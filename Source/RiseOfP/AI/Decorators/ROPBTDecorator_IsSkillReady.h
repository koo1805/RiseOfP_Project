#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTDecorator.h"
#include "ROPBTDecorator_IsSkillReady.generated.h"

class UROPMonsterSkillData;

/**
 * 지정한 스킬의 개별, 그룹 및 글로벌 쿨타임을 검사한다.
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_IsSkillReady : public UBTDecorator
{
    GENERATED_BODY()

public:
    UROPBTDecorator_IsSkillReady(
        const FObjectInitializer& ObjectInitializer);

    virtual FString GetStaticDescription() const override;

private:
    virtual bool CalculateRawConditionValue(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory) const override;

private:
    // 검사할 스킬
    UPROPERTY(EditAnywhere, Category = "Skill")
    TObjectPtr<UROPMonsterSkillData> SkillData;

    // 개별 및 그룹 쿨타임 검사
    UPROPERTY(EditAnywhere, Category = "Cooldown")
    bool bCheckCooldown = true;

    // 글로벌 쿨타임 검사
    UPROPERTY(EditAnywhere, Category = "Cooldown")
    bool bCheckGlobalCooldown = true;
};