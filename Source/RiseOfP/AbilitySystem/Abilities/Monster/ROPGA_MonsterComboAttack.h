// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Common/ROPGA_ComboAttackBase.h>
#include <AI/Defines/ROPAIStructs.h>
#include "ROPGA_MonsterComboAttack.generated.h"

class UROPMonsterSkillData;
class UROPAbilityTask_Tick;
class UROPPendingHitComponent;

struct FROPHitResult;
struct FROPSkillHitRow;

enum class EROPPendingHitResult : uint8;

/**
 * 몬스터 콤보 공격(스킬) Ability (서버 전용)
 *
 * 발동 : AI(BT)가 Event.Ability.MonsterSkill 이벤트를 보낸다. MakeSkillEventData로 만든 데이터에
 *        스킬 데이터(OptionalObject = UROPMonsterSkillData)와 대상(Target)이 들어 있다.
 *        시작 동작 = 스킬 데이터의 ActionName. 시작 스킬의 쿨타임은 발동시킨 쪽(BT Use Skill)이 건다.
 *
 * 진행 : 현재 동작 몽타주의 연결 구간(Input Window (ROP), 보통 InputWindow.Apply.Link)이 열리면
 *        그 구간의 연결을 위에서부터 보고 입력 태그가 비어 있고 조건(대상과의 거리·각도·확률)이 맞는 첫 연결로 넘긴다.
 *        확률은 연결마다 따로, 한 번만 굴린다 (실패한 연결은 그 구간 동안 다시 굴리지 않는다).
 *        구간이 열려 있는 동안에는 대상이 사거리로 들어올 수 있으므로 LinkCheckInterval마다 다시 검사한다
 *        (연결 검사 태스크 : 연결 구간이 열릴 때 만들고 닫히면 끝낸다. 구간 밖에서는 검사하지 않는다).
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

    /* 이벤트 데이터의 스킬 데이터의 시작 섹션. 몽타주에 없는 섹션이면 경고를 남기고 처음부터 재생한다 */
    virtual FName ResolveStartSection(const FGameplayEventData* TriggerEventData, const FName& StartAction) const override;

    /* 연결 구간이 열림 → 조건이 맞는 첫 연결로 넘긴다 */
    virtual void OnInputWindowOpened(const FGameplayTag& WindowTag) override;

    /* 연결 구간이 닫힘 → 열린 연결 구간이 더 없으면 연결 검사 태스크를 끝낸다 */
    virtual void OnInputWindowClosed(const FGameplayTag& WindowTag) override;

    /* 다음 동작으로 넘어감 → 이전 동작의 구간은 모두 사라졌으니 연결 검사 태스크를 끝낸다 */
    virtual void OnComboAdvanced(const FName& NewAction) override;

    /* 투사체가 노릴 대상 = 스킬 대상 */
    virtual AActor* GetProjectileTarget() const override { return GetSkillTarget(); }

private:
    /* 스킬 대상을 따라가는 모션 워핑 대상 지정 / 제거 (서버) */
    void SetSkillWarpTarget();
    void ClearSkillWarpTarget();

    /* 지금 스킬의 ImmuneTags로 바꿔 붙인다 (서버). nullptr이면 떼기만 */
    void ApplySkillImmuneTags(const UROPMonsterSkillData* Skill);

    /* 연결로 이어진 스킬에 쓰는 쿨타임 옵션 (스킬·그룹만 확인·적용, 전역 쿨타임은 건드리지 않는다) */
    static FROPSkillUseOptions MakeLinkCooldownOptions();

    /* 연결의 조건 검사 (타격 결과 조건 + 거리·각도 + 다음 스킬 쿨타임, 확률 제외). 상태를 바꾸지 않는다.
       조건은 연결의 확장 데이터(FROPMonsterComboLinkExtension)에 있다. 확장 데이터가 없는 연결은 통과.
       대상이 없으면 확장 데이터가 있는 연결은 통과하지 못한다 */
    bool CheckLinkCondition(const FROPComboLink& Link) const;

    /* 스킬 대상의 타격 확정 알림 연결 / 해제 (서버) */
    void BindSkillTargetHit();
    void UnbindSkillTargetHit();

    /* 새 동작 시작 : 이전 동작의 타격 기록을 비운다 */
    void ResetHitRecords();

    /* 스킬 대상의 타격 결과가 확정됨 (방어 유예 때문에 최대 0.2초 늦게 온다) */
    void HandleSkillTargetHitResolved(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow, EROPPendingHitResult Result);

    /* 연결 구간이 열려 있는지. 히트 조건 연결은 닫힌 뒤에도 LateHitResultWaitTime 동안 받는다 */
    bool IsLinkWindowUsable(const FROPComboLink& Link) const;

    /* 연결의 타격 결과 조건 (원작 ConditionHitTarget + HitDamageType). 상태를 바꾸지 않는다 */
    bool CheckLinkHitCondition(const struct FROPMonsterComboLinkExtension& Extension, const FGameplayTag& WindowTag) const;

    /* 연결의 확률 판정. 연결마다 한 번만 굴리고 결과를 LinkChanceResults에 기록한다 (이미 굴렸으면 그 결과).
       CheckLinkCondition을 통과한 연결에만 부른다. 확장 데이터가 없는 연결은 굴리지 않고 통과.
       LinkIndex : 현재 동작의 연결 목록에서 이 연결의 순번 (기록의 키) */
    bool RollLinkChance(const FROPComboLink& Link, int32 LinkIndex);

    /* 열린 구간의 연결을 위에서부터 보고 조건이 맞는 첫 연결로 넘긴다 (구간이 열릴 때 + 연결 검사 태스크의 틱) */
    void TryAdvanceByLink();

    /* 현재 동작에 구간이 열려 있는 몬스터 연결(입력 태그 없는 연결)이 하나라도 있는지 */
    bool HasOpenLinkWindow() const;

    /* 연결 검사 태스크를 상태에 맞춘다 : 열린 연결 구간이 있으면 만들고, 없으면 끝낸다 */
    void RefreshLinkCheckTask();

private:
    /* 연결 검사 태스크 (연결 구간이 열려 있는 동안만 있다) */
    UPROPERTY(Transient)
    TObjectPtr<UROPAbilityTask_Tick> LinkCheckTask;

    /* 연결 구간이 열려 있는 동안 연결 조건을 다시 검사하는 간격(초). 0이면 매 프레임 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo", meta = (ClampMin = "0"))
    float LinkCheckInterval = 0.05f;

    /* 스킬 대상 */
    TWeakObjectPtr<AActor> SkillTarget;

    /* 쓰고 있는 스킬 데이터 */
    TWeakObjectPtr<const UROPMonsterSkillData> CurrentSkill;

    /* 지금 붙여 둔 스킬 상태 태그 (스킬이 바뀌거나 끝나면 뗀다) */
    FGameplayTagContainer AppliedSkillImmuneTags;

    /* 연결별 확률 굴림 결과 (키 = 현재 동작의 연결 목록에서의 순번, 값 = 통과했는지).
       연결마다 한 번만 굴린다 : 거리·각도가 처음 맞은 순간에 굴리고, 그 구간이 닫히거나 다음 동작으로 넘어가면 지운다 */
    TMap<int32, bool> LinkChanceResults;

    /* 현재 동작에서 스킬 대상에게 닿은 타격 */
    struct FSkillHitRecord
    {
        FName RowName;
        double HitTime = 0.0;
        bool bProjectile = false;
        bool bPerfectGuarded = false;
        bool bHitAction = false;
        bool bDamaged = false;
    };
    TArray<FSkillHitRecord> SkillHitRecords;

    /* 닫힌 연결 구간과 닫힌 시각 */
    TMap<FGameplayTag, double> LateWindowCloseTimes;

    /* 현재 동작을 시작한 서버 시각 */
    double ActionStartTime = 0.0;

    TWeakObjectPtr<UROPPendingHitComponent> BoundPendingHit;
    FDelegateHandle HitResolvedHandle;

    /* 구간이 닫힌 뒤 타격 결과를 더 기다리는 시간(초). 방어 유예 상한(0.2초)보다 조금 길게 둔다 */
    UPROPERTY(EditDefaultsOnly, Category = "Combo", meta = (ClampMin = "0"))
    float LateHitResultWaitTime = 0.25f;

    /* 공격 중 회전용 모션 워핑 대상 이름 (몽타주의 워핑 노티파이와 같은 이름) */
    UPROPERTY(EditDefaultsOnly, Category = "Combo")
    FName SkillWarpTargetName = TEXT("SkillTarget");
};
