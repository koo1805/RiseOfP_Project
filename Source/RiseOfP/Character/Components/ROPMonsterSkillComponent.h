// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <UObject/PrimaryAssetId.h>
#include <GameplayTagContainer.h>
#include <AI/Defines/ROPAIStructs.h>
#include "ROPMonsterSkillComponent.generated.h"

class UROPMonsterSkillSetData;
class UROPMonsterSkillData;

/* 몬스터가 스킬 동작을 시작함 (서버) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnMonsterSkillStarted, const UROPMonsterSkillData* /*Skill*/);
struct FROPDamageEvent;
/**
 * 몬스터 스킬 쿨타임 상태 (서버, 복제 안 함)
 *
 * 스킬 데이터(UROPMonsterSkillData)의 쿨타임 값으로 "다음에 쓸 수 있는 시각"을 기억한다.
 *  - 스킬별 : 쓸 때 CooldownMin~Max 무작위. 처음 검사할 때 InitialCooldownMin~Max만큼 기다리게 한다.
 *  - 그룹별 : SkillGroup이 같은 스킬을 쓰면 그룹 전체에 GroupCooldownMin~Max.
 *  - 전역   : bUseGlobalCooldown인 스킬만 확인하고 건다 (GlobalCooldownMin~Max).
 * BT Use Skill 노드가 후보를 고를 때 IsSkillReady로 거르고, 어빌리티 발동에 성공하면 StartCooldown을 부른다.
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent))
class RISEOFP_API UROPMonsterSkillComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPMonsterSkillComponent();

    /* 글로벌 쿨타임 체크 */
    bool IsSkillGlobalReady() const;

    /* 전역 쿨타임 걸기 : 지금부터 Min~Max 무작위. 이미 걸린 전역 쿨타임의 남은 시간이 더 길면 그대로 둔다.
       전역 쿨타임을 거는 곳(StartCooldown, BT 글쿨 설정 태스크)은 모두 이 함수를 거친다 */
    void SetGlobalCooldown(float Min, float Max);

    /* 남은 쿨타임(초, 스킬·그룹·전역 중 가장 긴 것). 디버그용 */
    float GetRemainingCooldown(const UROPMonsterSkillData* Skill) const;

    /* 스킬 사용 가능한지 조건 검사 (거리·각도 + IsSkillReady) */
    bool CanUseSkill(
        const struct FROPSkillCandidate* Candidate,
        const AActor* Target,
        const float NewMinLocation = 0.0f,
        const float NewMaxLocation = 0.0f,
        const FROPSkillUseOptions& Options = FROPSkillUseOptions()
    ) const;

    /* 스킬 세트 지정 + 스킬 테이블 만들기 (몬스터가 PostInitializeComponents에서 부른다, 서버) */
    void SetSkillSet(const UROPMonsterSkillSetData* InSkillSet);

    /* 전투 시작 (대상을 처음 잡았을 때) : 테이블의 모든 스킬에 초기 쿨타임을 건다. 이미 전투 중이면 아무것도 안 함 */
    void BeginCombat();

    /* 전투 끝 : 전투 상태 태그, 타이머, 쿨타임을 정리한다. */
    void EndCombat();

    /* 모든 쿨타임 초기화 (전투 리셋 등) */
    void ResetCooldowns();

    /* 스킬을 썼다 : 스킬·그룹·전역 쿨타임 시작.
       Options : 어떤 쿨타임을 걸지 (bApplyCooldown / bApplyGlobalCooldown). 기본은 전부 건다 */
    void StartCooldown(const UROPMonsterSkillData* Skill, const FROPSkillUseOptions& Options = FROPSkillUseOptions());

    /* 스킬 사용 횟수 ("N번 쓰면 쉰다" 판정용). BT Use Skill이 스킬을 실제로 시작했을 때 올린다. */
    void AddSkillUseCount();

    /* BT Reset Skill Count 태스크가 0으로 되돌린다(CheckSkillCount 데코레이터는 읽기만).전투가 끝나면 0 */
    void ResetSkillUseCount();

    /* 지금 쓰는 스킬의 대상 (서버). 몬스터 콤보 어빌리티가 발동할 때 넣고 끝날 때 비운다.
       스킬 몽타주의 노티파이(UseNavi 등)가 AI 컨트롤러·블랙보드를 거치지 않고 같은 대상을 쓰게 한다.
       어빌리티의 연결 조건 검사도 같은 대상을 보므로, 쫓는 대상과 거리를 재는 대상이 어긋나지 않는다 */
    void SetCurrentSkillTarget(AActor* InTarget);
    void ClearCurrentSkillTarget(const AActor* InTarget);

    /* 스킬 동작이 실제로 시작됐다 (서버). 몬스터 콤보 어빌리티가 발동할 때와 연결로 다음 스킬에 넘어갈 때 부른다.
       쿨타임(StartCooldown)과는 별개다 : 쿨타임 없이 이어지는 스킬도 알린다. 보스 대사 등이 OnSkillStarted를 구독한다 */
    void NotifySkillStarted(const UROPMonsterSkillData* Skill);

    FROPOnMonsterSkillStarted OnSkillStarted;

    /* 글로벌 쿨타임 초기화 */
    inline void ClearGlobalCooldown() { GlobalReadyTime = 0.0; }
   
public:
    /* 지금 쓸 수 있는지 (스킬·그룹·전역 쿨타임). 상태를 바꾸지 않는다.
       테이블에 없는 스킬(세트에 빠진 스킬)은 스킬 쿨타임이 없는 것으로 보고 그룹·전역만 검사한다 */
       /* Options : 어떤 쿨타임을 확인할지 (bCheckCooldown / bCheckGlobalCooldown). 기본은 전부 확인 */
    bool IsSkillReady(const UROPMonsterSkillData* Skill, const FROPSkillUseOptions& Options = FROPSkillUseOptions()) const;

    /* 이 몬스터 스킬 세트의 목록(ListTag)에서 지금 쓸 수 있는(CanUseSkill) 후보 중 가중치로 하나. 없으면 nullptr */
    const FROPSkillCandidate* PickFromList(const FGameplayTag& ListTag, const AActor* Target, const FROPSkillUseOptions& Options = FROPSkillUseOptions()) const;

    /* 그 목록에 지금 쓸 수 있는 후보가 하나라도 있는지 */
    bool HasUsableSkillInList(const FGameplayTag& ListTag, const AActor* Target, const FROPSkillUseOptions& Options = FROPSkillUseOptions()) const;

public:
    /* 디버그 로그를 켰는지 (콘솔 변수 ROP.Debug.MonsterSkill). 몬스터 콤보 어빌리티의 연결 로그도 이 값을 본다 */
    static bool IsDebugLogEnabled();

public:
    bool IsInCombat() const { return bInCombat; }
    const UROPMonsterSkillSetData* GetSkillSet() const { return SkillSet; }
    int32 GetSkillUseCount() const { return SkillUseCount; }

    /* 마지막으로 쉰(전역 쿨타임) 뒤에 스킬을 썼는지. 공격한 다음에만 물러나게 할 때 쓴다 (TargetAllyCount 데코레이터) */
    bool HasUsedSkillSinceRest() const { return bUsedSkillSinceRest; }
    AActor* GetCurrentSkillTarget() const { return CurrentSkillTarget.Get(); }

private:
    /* 스킬 테이블 키 = 스킬 데이터 에셋 ID (값 타입이라 에셋 수명과 상관없고 로그에 그대로 보인다) */
    static FPrimaryAssetId MakeSkillKey(const UROPMonsterSkillData* Skill);

    /* 테이블에서 찾기. 없으면 nullptr */
    const FROPMonsterSkillRuntime* FindRuntime(const UROPMonsterSkillData* Skill) const;

    /* 테이블에서 찾기. 없으면 추가 */
    FROPMonsterSkillRuntime& FindOrAddRuntime(const UROPMonsterSkillData* Skill);

    /* 초기 쿨타임 걸기 (남은 시간이 더 길면 그대로) */
    void ApplyInitialCooldown(FROPMonsterSkillRuntime& Runtime, double Now) const;

    /* 현재 시간 반환 */
    double GetNow() const;


private:
    /* 이 몬스터의 스킬 세트 (몬스터의 SkillSet) */
    UPROPERTY(Transient)
    TObjectPtr<const UROPMonsterSkillSetData> SkillSet;

    /* 스킬 테이블 : 스킬 에셋 ID → 실행 상태 */
    UPROPERTY(Transient)
    TMap<FPrimaryAssetId, FROPMonsterSkillRuntime> SkillTable;

    /* 그룹별 다음 사용 가능 시각 */
    TMap<FName, double> GroupReadyTimes;

    /* 전역 다음 사용 가능 시각 */
    double GlobalReadyTime = 0.0;

    /* 전투 중인지 (BeginCombat ~ EndCombat) */
    bool bInCombat = false;

    /* 전투 시작 시각 (디버그 로그용) */
    double CombatStartTime = 0.0;

    /* 스킬 사용 횟수 (마지막으로 되돌린 뒤부터) */
    int32 SkillUseCount = 0;

    /* 스킬을 쓰면 켜지고, 전역 쿨타임이 걸리거나 전투가 끝나면 꺼진다 */
    bool bUsedSkillSinceRest = false;

    /* 지금 쓰는 스킬의 대상 */
    TWeakObjectPtr<AActor> CurrentSkillTarget;

#pragma region ChoseSkill

public:
    /* 접근 전 가중치 추첨. 같은 대상과 목록이면 유효한 선택을 유지한다. */
    bool ChooseSkill(
        const FGameplayTag& ListTag, 
        const AActor* Target, 
        const FROPSkillUseOptions& Options = FROPSkillUseOptions(),
        bool bCheckRange = false, bool bCheckAngle = false);

    bool HasChosenSkillFor(const AActor* Target) const { return HasChosenSkill() && ChosenTarget.Get() == Target; }
    uint32 GetChoiceRevision() const { return ChoiceRevision; }
    bool IsChosenSkillInRange(const AActor* Target, bool bCheckMin = true,
        bool bCheckMax = true, bool bCheckAngle = true) const;

    /* 선선택 스킬 초기화 */
    void ClearChosenSkill();

    const FROPSkillCandidate* GetChosenSkill() const { return ChosenTarget.IsValid() && ChosenSkill.Skill ? &ChosenSkill : nullptr; }
    bool HasChosenSkill() const { return GetChosenSkill() != nullptr; }

private:
    /* 선선택 스킬 */
    UPROPERTY(Transient)
    FROPSkillCandidate ChosenSkill;

    TWeakObjectPtr<const AActor> ChosenTarget;

    FGameplayTag ChosenListTag;
    uint32 ChoiceRevision = 0;

    bool MatchesSkillRange(const UROPMonsterSkillData* Skill, const AActor* Target,
        bool bCheckMin, bool bCheckMax, bool bCheckAngle) const;
#pragma endregion

protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

#pragma region StateTag
public:
    /** 서버에서 전투 상태 태그를 한 번만 부여한다. 이미 부여한 경우도 성공이다. */
    bool AddMonsterStateTag(FGameplayTag Tag);

    /** 이 컴포넌트가 부여한 카운트만 회수한다. 이미 제거된 경우도 성공이다. */
    bool RemoveMonsterStateTag(FGameplayTag Tag);

    /** 다른 GE나 노티파이가 부여한 태그는 포함하지 않는다. */
    bool HasMonsterStateTag(FGameplayTag Tag) const { return OwnedMonsterStateTags.HasTagExact(Tag); }

private:
    void ClearMonsterStateTags();

    /* 태그마다 ASC의 LooseTag 카운트 하나만 소유한다. */
    FGameplayTagContainer OwnedMonsterStateTags;
#pragma endregion

#pragma region Timer
public:
    /** 전투 시작 및 아래 상태 태그 소비 시 시작할 타이머. None이면 사용하지 않는다. */
    UPROPERTY(EditAnywhere, Category = "Timer|State")
    FName StateTimerName;

    UPROPERTY(EditAnywhere, Category = "Timer|State", meta = (Categories = "State"))
    FGameplayTag StateTimerRestartTag;

    UPROPERTY(EditAnywhere, Category = "Timer|State", meta = (ClampMin = "0.0"))
    float StateTimerMinTime = 20.f;

    UPROPERTY(EditAnywhere, Category = "Timer|State", meta = (ClampMin = "0.0"))
    float StateTimerMaxTime = 30.f;

    /* 타이머 시작 및 재시작 */
    void StartTimer(FName TimerName, float MinTime, float MaxTime);

    /* 타이머 제거 */
    void ClearTimer(FName TimerName);

    /* 타이머 만료 여부 */
    bool IsTimerElapsed(FName TimerName) const;

    /* 타이머 남은 시간 */
    double GetRemainingTime(FName TimerName) const;

private:
    void RestartStateTimer();

    /* BT 타이머별 만료 시각 */
    TMap<FName, double> TimerEndTimes;
#pragma endregion

#pragma region TakeDamage
private:
    // 피격 감지 기능 사용 여부
    UPROPERTY(EditAnywhere, Category = "TakeDamage")
    bool bUseTakeDamage = false;

    // 피격 상태 유지 시간
    UPROPERTY(EditAnywhere, Category = "TakeDamage",
        meta = (ClampMin = "0.01"))
    float TakeDamageDuration = 1.f;

    // 피격 이벤트 등록 및 해제
    void RegisterDamageEvent();
    void UnregisterDamageEvent();

    // 피해 발생 시 호출
    void HandleDamageApplied(const FROPDamageEvent& DamageEvent);

    // 피격 상태 제거
    void ClearTakeDamageTag();

    FDelegateHandle DamageEventHandle;
    FTimerHandle TakeDamageTimerHandle;

#pragma endregion

};
