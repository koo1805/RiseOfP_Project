// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <BehaviorTree/BTTaskNode.h>
#include <BehaviorTree/BehaviorTreeTypes.h>
#include <GameplayAbilitySpecHandle.h>
#include "ROPBTTask_PlayOpening.generated.h"

class UAnimMontage;
class UAbilitySystemComponent;

/** Play Opening 태스크 노드 메모리 (AI마다 따로) */
struct FROPPlayOpeningMemory
{
    /* 발동한 등장 어빌리티 스펙 */
    FGameplayAbilitySpecHandle AbilityHandle;

    /* 그 어빌리티의 ASC */
    TWeakObjectPtr<UAbilitySystemComponent> ASC;
};

/**
 * 몬스터 등장 (서버)
 *
 *  1. 등장 몽타주를 고른다 (OpeningMontage 중 무작위, 비어 있으면 ActionName으로 액션 그룹에서).
 *  2. 등장 어빌리티(UROPGA_MonsterOpening, Asset Tag Ability.Action.MonsterOpening)를 Event.Ability.MonsterOpening 이벤트로 발동한다.
 *     이벤트 데이터 = 몽타주 + 현재 대상(있으면 대기 없이 바로 일어난다).
 *  3. 어빌리티가 끝날 때까지 기다린다. 대기 자세 → 깨우기(Event.AI.Opening.Wake, 대상 선정 서비스가 보냄) → 일어나기는 어빌리티가 처리한다.
 *  4. 어빌리티가 끝나면 정상 종료든 취소(피격 등)든 시작 행동 키(InitialBehaviorKey, 기본 InitialBehavior)를 None으로 바꾸고 성공. 맞아서 깨어난 몬스터가 다시 대기 자세로 돌아가지 않게.
 *     태스크가 중단되면 어빌리티를 취소하고 같은 키를 None으로 바꾼다.
 * 몽타주를 못 찾거나 발동에 실패해도 시작 행동 키를 None으로 바꾸고 실패한다 (등장 없이 전투로).
 */
UCLASS(DisplayName = "Play Opening (ROP)")
class RISEOFP_API UROPBTTask_PlayOpening : public UBTTaskNode
{
    GENERATED_BODY()

public:
    UROPBTTask_PlayOpening(const FObjectInitializer& ObjectInitializer);

protected:
    virtual void InitializeFromAsset(UBehaviorTree& Asset) override;
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
    virtual uint16 GetInstanceMemorySize() const override;
    virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
    virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
    virtual FString GetStaticDescription() const override;

private:
    /* 재생할 등장 몽타주 (OpeningMontage가 우선, 비어 있으면 ActionName으로 액션 그룹에서 찾음) */
    UAnimMontage* ResolveMontage(const AActor* Avatar) const;

    /* ASC에서 등장 어빌리티 스펙 핸들 (Asset Tag Ability.Action.MonsterOpening) */
    static FGameplayAbilitySpecHandle FindOpeningAbilityHandle(UAbilitySystemComponent* ASC);

    /* 스펙이 실행 중인지 */
    static bool IsAbilityActive(UAbilitySystemComponent* ASC, const FGameplayAbilitySpecHandle& Handle);

    /* 등장이 끝났음을 블랙보드에 기록 (InitialBehaviorKey = None → BT가 공통 전투 가지로 간다) */
    void MarkOpeningDone(UBehaviorTreeComponent& OwnerComp) const;

private:
    /* 등장 몽타주 후보 (무작위로 하나). 첫 섹션 = 대기 루프, 깨어나면 넘어갈 섹션(어빌리티 WakeSectionName, 기본 End) = 일어나기 */
    UPROPERTY(EditAnywhere, Category = "Opening")
    TArray<TObjectPtr<UAnimMontage>> OpeningMontage;

    /* OpeningMontage가 비어 있을 때 액션 그룹에서 찾을 동작 이름 */
    UPROPERTY(EditAnywhere, Category = "Opening")
    FName ActionName;

    /* 이미 있는 대상 (있으면 대기 없이 바로 일어난다) */
    UPROPERTY(EditAnywhere, Category = "Blackboard")
    FBlackboardKeySelector TargetKey;

    /* 시작 행동 (enum EROPMonsterInitialBehavior). 등장이 끝나면(취소 포함) None으로 바꾼다 */
    UPROPERTY(EditAnywhere, Category = "Blackboard")
    FBlackboardKeySelector InitialBehaviorKey;
};
