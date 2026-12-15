// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include "ROPGA_MonsterComboAttack.generated.h"

class UROPMonsterSkillData;

/**
 * 몬스터 콤보 공격(스킬) Ability (서버 전용)
 *
 * 발동 : AI(BT)가 Event.Ability.MonsterSkill 이벤트를 보낸다. MakeSkillEventData로 만든 데이터에
 *        스킬 데이터(OptionalObject = UROPMonsterSkillData)와 대상(Target)이 들어 있다.
 *        시작 동작 = 스킬 데이터의 ActionName, 발동하면 몬스터의 스킬 쿨타임(UROPMonsterSkillComponent)을 건다.
 *
 * 진행 : 현재 동작 몽타주의 연결 구간(Input Window (ROP), 보통 InputWindow.Apply.Link)이 열리면
 *        그 구간의 연결을 위에서부터 보고 입력 태그가 비어 있고 조건(대상과의 거리·각도·확률)이 맞는 첫 연결로 넘긴다.
 *        다음 몽타주는 연결의 StartSection부터 재생된다. 맞는 연결이 없으면 현재 몽타주가 끝날 때 종료.
 *        원작 LAnimNotifyState_NPCSkillLink (SkillLinkOverride { ConditionRange, SkillDistMax, SkillRangeAngleStart/End,
 *        UseSkillId, LinkSkillStartSectionOverride })에 대응한다. 원작의 Priority는 연결 순서로 대신한다.
 *
 * 공격 중 회전 : 대상을 따라가는 모션 워핑 대상(SkillWarpTargetName, 기본 SkillTarget)을 발동할 때 지정하고 끝날 때 지운다.
 *        몽타주의 모션 워핑 노티파이(원작 SkillMove 구간을 옮긴 것, Scripts/place_skill_rotate_warp.py)가 그 구간 동안 대상 쪽으로 돈다.
 *
 * 몽타주는 어빌리티가 재생하므로 클라이언트로 복제된다 (ASC 몽타주 복제).
 */
UCLASS()
class RISEOFP_API UROPGA_MonsterComboAttack : public UROPGA_ComboAttackBase
{
    GENERATED_BODY()

public:
    UROPGA_MonsterComboAttack();

public:
    /* 발동 이벤트 데이터 생성 (BT 등). Skill = 쓸 스킬, Target = 연결 조건·회전을 판정할 대상 */
    static FGameplayEventData MakeSkillEventData(const UROPMonsterSkillData* Skill, AActor* Target);

    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
    virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
    /* 스킬 대상 (발동 이벤트의 Target). 없을 수 있다 */
    FORCEINLINE AActor* GetSkillTarget() const { return SkillTarget.Get(); }

    /* 쓰고 있는 스킬 데이터 (발동 이벤트의 OptionalObject) */
    FORCEINLINE const UROPMonsterSkillData* GetCurrentSkill() const { return CurrentSkill.Get(); }

protected:
    /* 이벤트 데이터의 스킬 데이터의 동작 이름 */
    virtual FName ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const override;

    /* 연결 구간이 열림 → 조건이 맞는 첫 연결로 넘긴다 */
    virtual void OnInputWindowOpened(const FGameplayTag& WindowTag) override;

private:
    /* 스킬 대상을 따라가는 모션 워핑 대상 지정 / 제거 (서버) */
    void SetSkillWarpTarget();
    void ClearSkillWarpTarget();

    /* 연결 조건 검사 (거리·각도 후 확률). 대상이 없으면 조건이 켜진 연결은 통과하지 못한다 */
    bool CheckLinkCondition(const FROPComboLink& Link);

    /* OnInputWindowOpened를 묶는 void 함수(타이머 때문) */
    void CheckLinks();

private:
    /* 스킬 대상 */
    TWeakObjectPtr<AActor> SkillTarget;

    /* 쓰고 있는 스킬 데이터 */
    TWeakObjectPtr<const UROPMonsterSkillData> CurrentSkill;

    /* 공격 중 회전용 모션 워핑 대상 이름 (몽타주의 워핑 노티파이와 같은 이름) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo")
    FName SkillWarpTargetName = TEXT("SkillTarget");

private:
    /* 확률 검사를 수행했는가? */    
    struct FLinkChanceState
    {
        bool bChanceChecked = false;
        bool bChancePassed = false;
    };

    TMap<FGameplayTag, FLinkChanceState> WindowChanceStates;

    FTimerHandle LinkCheckTimer;

};
