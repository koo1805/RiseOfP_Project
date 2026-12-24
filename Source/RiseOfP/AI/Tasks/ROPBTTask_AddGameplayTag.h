// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/BTTaskNode.h"
#include "GameplayTagContainer.h"
#include "ROPBTTask_AddGameplayTag.generated.h"

/**
 * 스킬 컴포넌트를 통해 몬스터에게 전투 상태 태그를 부여한다.
 * 같은 태그를 반복 요청해도 카운트가 늘어나지 않는다.
 * 다른 시스템이 부여한 태그와 별도로 관리하며, 전투 종료 시 정리된다.
 * 도중에 소비하는 상태는 RemoveGameplayTag 태스크나 스킬 컴포넌트에서 제거한다.
 */
UCLASS()
class RISEOFP_API UROPBTTask_AddGameplayTag : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UROPBTTask_AddGameplayTag(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual FString GetStaticDescription() const override;

private:
    /* 몬스터에게 추가할 상태 태그 */
    UPROPERTY(EditAnywhere, Category = "GameplayTag", meta = (Categories = "State"))
    FGameplayTag GameplayTag;
};
