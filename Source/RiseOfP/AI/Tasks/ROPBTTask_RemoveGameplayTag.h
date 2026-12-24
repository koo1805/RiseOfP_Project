// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "GameplayTagContainer.h"
#include "ROPBTTask_RemoveGameplayTag.generated.h"

/**
 * 스킬 컴포넌트가 부여한 전투 상태 태그를 제거한다. 이미 제거한 경우에도 성공한다.
 */
UCLASS()
class RISEOFP_API UROPBTTask_RemoveGameplayTag : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UROPBTTask_RemoveGameplayTag(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const override;

private:
    /* 몬스터에게서 제거할 상태 태그 */
    UPROPERTY(EditAnywhere, Category = "GameplayTag", meta = (Categories = "State"))
    FGameplayTag GameplayTag;
};
