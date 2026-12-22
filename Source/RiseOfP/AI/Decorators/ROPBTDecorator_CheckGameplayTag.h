// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "BehaviorTree/Decorators/BTDecorator_CheckGameplayTagsOnActor.h"
#include "ROPBTDecorator_CheckGameplayTag.generated.h"

/**
 * 블랙보드에 지정된 액터의 GameplayTag를 주기적으로 검사하는 Decorator.
 *
 * 엔진 기본 UBTDecorator_CheckGameplayTagsOnActor를 상속받아
 * 기존 태그 검사 기능을 유지하면서 Observer Aborts를 지원하도록 확장한다.
 *
 * CheckInterval마다 태그 조건을 재평가하고 Observer Aborts 설정에 따라
 * 현재 실행 중인 브랜치를 중단하거나 우선순위가 높은 브랜치로 전환한다.
 *
 * 검사 대상 액터는 IGameplayTagAssetInterface를 구현해야 한다.
 *
 * 사용 예시
 * - 대치 이동 중 타겟의 공격 태그가 활성화되면 회피 브랜치로 전환
 * - 특정 강화 버프 보유 여부에 따른 행동 분기
 */
UCLASS()
class RISEOFP_API UROPBTDecorator_CheckGameplayTag : public UBTDecorator_CheckGameplayTagsOnActor
{
	GENERATED_BODY()
public:
    UROPBTDecorator_CheckGameplayTag(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void TickNode(
        UBehaviorTreeComponent& OwnerComp,
        uint8* NodeMemory,
        float DeltaSeconds) override;

private:
    /* 태그 조건 재검사 주기 (초). 값이 작을수록 태그 변화에 빠르게 반응한다. */
    UPROPERTY(EditAnywhere, Category = "GameplayTagCheck",
        meta = (ClampMin = "0.01"))
    float CheckInterval = 0.1f;
};
