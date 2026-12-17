// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <BehaviorTree/Tasks/BTTask_BlackboardBase.h>
#include <GameplayAbilitySpecHandle.h>
#include <GameplayTagContainer.h>
#include <AI/Defines/ROPAIStructs.h>
#include <AI/Defines/ROPAIEnums.h>
#include "ROPBTTask_UseSkill.generated.h"

class UAbilitySystemComponent;

/** Use Skill 태스크 노드 메모리 (AI마다 따로) */
struct FROPUseSkillMemory
{
    /* 발동한 어빌리티 스펙 */
    FGameplayAbilitySpecHandle AbilityHandle;

    /* 그 어빌리티의 ASC */
    TWeakObjectPtr<UAbilitySystemComponent> ASC;
};

/**
 * 스킬(몬스터 콤보 공격) 사용 (서버)
 *
 *  1. 후보(스킬 데이터 + 가중치) 중 대상과의 거리·각도가 맞고 쿨타임이 끝난 것만 남기고 가중치로 하나를 뽑는다. 맞는 후보가 없으면 실패 (트리가 이동 등 다른 갈래로).
 *  2. DynamicTag에 AbilityTag(기본 Monster.Ability.BasicAttack)가 있는 스펙(몬스터 콤보 어빌리티)을 Event.Ability.MonsterSkill 이벤트로 발동한다.
 *     태그는 몬스터 초기 어빌리티 세트에서 부여할 때 붙인다 (플레이어의 입력 태그와 같은 방식).
 *     이벤트 데이터 = 스킬 데이터 + 대상 (UROPGA_MonsterComboAttack::MakeSkillEventData).
 *  3. 어빌리티가 끝날 때까지 기다린다 (콤보 연결은 어빌리티가 처리). 끝나면 성공.
 *     태스크가 중단되면 어빌리티를 취소한다.
 * 쿨타임은 몬스터의 UROPMonsterSkillComponent가 갖고, 어빌리티가 발동할 때 건다.
 */
UCLASS(DisplayName = "Use Skill (ROP)")
class RISEOFP_API UROPBTTask_UseSkill : public UBTTask_BlackboardBase
{
    GENERATED_BODY()

public:
    UROPBTTask_UseSkill(const FObjectInitializer& ObjectInitializer);

protected:
    virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual EBTNodeResult::Type AbortTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) override;
    virtual void TickTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds) override;
    virtual uint16 GetInstanceMemorySize() const override;
    virtual void InitializeMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryInit::Type InitType) const override;
    virtual void CleanupMemory(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTMemoryClear::Type CleanupType) const override;
    virtual FString GetStaticDescription() const override;

private:
    /* 거리·각도·쿨타임이 맞는 후보 중 가중치로 하나. 없으면 nullptr */
    const FROPSkillCandidate* PickCandidate(UBehaviorTreeComponent& OwnerComp) const;

    /* ASC에서 DynamicTag에 AbilityTag가 있는 스펙 핸들 */
    FGameplayAbilitySpecHandle FindAbilityHandle(UAbilitySystemComponent* ASC) const;

    /* 스펙이 실행 중인지 */
    static bool IsAbilityActive(UAbilitySystemComponent* ASC, const FGameplayAbilitySpecHandle& Handle);

#pragma region [Skill]
private:
    /* 후보 (위에서부터의 순서는 의미 없음, 가중치로 뽑는다) */
    UPROPERTY(EditAnywhere, Category = "Skill")
    EROPSkillSelectionMode SelectionMode = EROPSkillSelectionMode::WeightedCandidates;

    // 가중치 모드에서만 표시 : 몬스터 스킬 세트(AROPMonsterBase::SkillSet)의 어느 목록에서 고를지. 기본 Monster.SkillList.Normal
    UPROPERTY(EditAnywhere, Category = "Skill",
        meta = (
            Categories = "Monster.SkillList",
            EditCondition =
            "SelectionMode == EROPSkillSelectionMode::WeightedCandidates",
            EditConditionHides
            ))
    FGameplayTag ListTag;

    // 지정 스킬 모드에서만 표시
    UPROPERTY(EditAnywhere, Category = "Skill",
        meta = (
            EditCondition =
            "SelectionMode == EROPSkillSelectionMode::SpecifiedSkill",
            EditConditionHides
            ))
    FROPSkillCandidate SpecifiedSkill;

    /* 쿨타임을 확인할지 / 쓰면 걸지 (원작 BTask_UseSkill의 플래그 4개). 기본은 전부 켜짐.
       예 : 전역 쿨타임과 상관없이 쓰는 돌진 = 전역 쿨타임 확인·걸기 끔 */
    UPROPERTY(EditAnywhere, Category = "Skill")
    FROPSkillUseOptions CooldownOptions;

#pragma endregion

private:
    /* 발동할 어빌리티 (부여된 스펙 중 DynamicTag에 이 태그가 있는 것) */
    UPROPERTY(EditAnywhere, Category = "Ability", meta = (Categories = "Monster.Ability"))
    FGameplayTag AbilityTag;

};
