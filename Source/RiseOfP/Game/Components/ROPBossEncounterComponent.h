// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayTagContainer.h>
#include <Sound/ROPMonologueRow.h>
#include "ROPBossEncounterComponent.generated.h"

class AROPBossSpawnPoint;
class AROPMonsterBase;
class UROPMonsterSkillComponent;
class UROPMonsterSkillData;
class AROPCharacterBase;
class UAbilitySystemComponent;

/* 마지막 페이즈 보스까지 죽었다 (서버에서만). 받는 쪽(GameMode)이 클리어 처리한다 */
DECLARE_MULTICAST_DELEGATE(FROPOnAllBossesDefeated);

/* 페이즈 전환 : 죽은 보스를 치웠고 다음 보스를 세우기 직전이다 (화면은 검다). 받는 쪽(GameMode)이 플레이어를 다시 세운다 */
DECLARE_MULTICAST_DELEGATE(FROPOnBossPhaseSwapping);

/**
 * 보스 관리 컴포넌트 (인게임 GameMode의 컴포넌트, 서버 전용)
 *
 * 하는 일
 *  - 맵에 놓인 보스 스폰 포인트(AROPBossSpawnPoint)를 모아 페이즈 번호순으로 정리한다
 *  - SpawnBoss : 첫 페이즈 보스를 그 자리에 스폰한다 (자리 아래 바닥을 찾아 캡슐 절반 높이만큼 올려 세운다)
 *  - EngageBoss : 보스가 쫓을 대상(입장한 플레이어들)을 알려 준다. 보스의 AI 컨트롤러가 이들을 시야와 무관하게 후보로 보고,
 *                대상 선정 서비스가 대상을 잡으면서 등장 대기 중인 보스를 깨운다. 이후 페이즈 보스에게도 같은 대상을 알려 준다
 *  - DespawnBoss : 살아 있는 보스를 없앤다 (보스방 입장이 취소됐을 때)
 *  - 보스가 죽으면(State.Dead)
 *      · 다음 페이즈 포인트가 있으면 : 죽는 동작을 보여 준 뒤 화면을 암전하고, 검은 화면에서 죽은 보스를 없애고 다음 보스를 스폰한 뒤 밝힌다
 *        (암전은 GameState의 SetBossPhaseBlackout으로 알린다 → 복제 → 각 클라이언트의 HUD)
 *      · 없으면 : OnAllBossesDefeated를 낸다
 *  - 지금 보스가 바뀔 때마다 인게임 GameState에 기록한다 (AROPGSInGame::SetCurrentBoss → 복제)
 *
 * 언제 부를지는 GameMode가 정한다 (보스방 입장 시작 → SpawnBoss, 통과자가 안쪽에 도착 → EngageBoss, 입장 취소 → DespawnBoss).
 * 스폰된 보스는 처음 행동(InitialBehavior, 기본 Opening)에 따라 등장 동작의 대기 구간에서 기다리다가, 대상이 생기면 깨어난다.
 */
UCLASS()
class RISEOFP_API UROPBossEncounterComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UROPBossEncounterComponent();

protected:
    virtual void InitializeComponent() override;

#pragma region [Member Functions]
public:
    /* 첫 페이즈 보스를 스폰한다. 이미 보스가 있으면 아무것도 하지 않는다. 스폰했거나 이미 있으면 true */
    bool SpawnBoss();

    /* 보스가 쫓을 대상을 알려 준다 (등장 대기 중이면 깨어난다). 보스가 아직 없으면 기억해 두었다가 스폰할 때 알려 준다 */
    void EngageBoss(const TArray<AROPCharacterBase*>& Targets);

    /* 살아 있는 보스를 없앤다 (없으면 아무것도 하지 않는다) */
    void DespawnBoss();

    /* 진행 중인 페이즈 전환을 그만둔다 (전멸 등으로 보스전이 끝났을 때). 암전을 걷고, 아직 바꾸지 않았으면 다음 보스는 나오지 않는다.
       전환 중이 아니면 아무것도 하지 않는다 */
    void CancelPhaseTransition();

    /* 지금 보스 (없으면 nullptr) */
    AROPMonsterBase* GetCurrentBoss() const { return CurrentBoss.Get(); }

    /**
     * 보스가 대사를 할 만한 일이 생겼다 (서버). 지금 보스의 클래스와 그 일로 보스 대사 표에서 대사 묶음을 찾고,
     * 간격·횟수·다른 대사가 나오는 중인지 본 뒤 줄 하나를 골라 GameState의 멀티캐스트로 모든 클라이언트에 알린다.
     * 맞는 대사가 없으면 아무것도 하지 않는다. SkillName은 UseSkill일 때만 쓴다
     */
    void NotifyMonologueEvent(EROPBossMonologueEvent Event, FName SkillName = NAME_None);

public:
    /* 마지막 페이즈 보스까지 죽었다 (서버에서만) */
    FROPOnAllBossesDefeated OnAllBossesDefeated;

    /* 페이즈 전환 중 보스를 바꾸는 순간 (서버에서만) */
    FROPOnBossPhaseSwapping OnPhaseSwapping;

private:
    /* 대사 묶음에서 줄 하나를 골라 모든 클라이언트에 알린다. 간격·횟수가 안 맞거나 다른 대사가 나오는 중이면 false.
       bInterrupt면 나오던 대사를 끊는다 */
    bool TryPlayMonologueRow(FName RowName, bool bInterrupt);

    /* 예약한 대사(행의 Delay)를 말할 때가 됐다 */
    void HandleDelayedMonologue(FName RowName);

    /* 예약한 대사를 모두 취소한다 (보스가 죽거나 바뀔 때) */
    void ClearDelayedMonologues();

    /* 보스가 쫓는 플레이어가 모두 쓰러졌는지 (원작 필살기 대사의 조건 E_DEAD_CHECK) */
    bool AreAllEngagedTargetsDown() const;

    /* 월드의 보스 스폰 포인트를 모아 페이즈 번호순으로 정리한다 */
    void CollectSpawnPoints();

    /* SpawnPoints의 StartIndex 번째부터 살펴 처음 쓸 수 있는 포인트의 보스를 스폰하고 지금 보스로 삼는다. 스폰했으면 true */
    bool SpawnBossFromIndex(int32 StartIndex);

    /* 스폰 포인트 하나에서 보스를 스폰한다. 실패하면 nullptr */
    AROPMonsterBase* SpawnBossAt(const AROPBossSpawnPoint* SpawnPoint) const;

    /* 스폰 포인트 아래 바닥을 찾아, 보스가 설 캡슐 중심 위치를 돌려준다 (바닥을 못 찾으면 포인트 높이 기준) */
    FVector ResolveSpawnLocation(const AROPBossSpawnPoint* SpawnPoint, float CapsuleHalfHeight) const;

    /* 기억해 둔 대상을 보스의 AI 컨트롤러에 넘긴다 */
    void ApplyEngagedTargets(AROPMonsterBase* Boss) const;

    /* 지금 보스를 GameState에 기록한다 (복제 → 클라이언트의 보스 체력바 등이 읽는다) */
    void PublishCurrentBoss() const;

    /* 보스의 사망 태그(State.Dead)를 구독 / 해제 */
    void BindBossDeath(AROPMonsterBase* Boss);
    void UnbindBossDeath();
    void HandleBossDeadTagChanged(const FGameplayTag Tag, int32 NewCount);

    /* 지금 보스의 스킬 시작 알림(UROPMonsterSkillComponent::OnSkillStarted)을 구독·해제한다 (스킬 대사용) */
    void BindBossSkill(AROPMonsterBase* Boss);
    void UnbindBossSkill();
    void HandleBossSkillStarted(const UROPMonsterSkillData* Skill);

    /* SpawnPoints의 StartIndex 번째부터 살펴 처음 쓸 수 있는 포인트의 순번을 돌려준다 (없으면 INDEX_NONE) */
    int32 FindUsablePointIndex(int32 StartIndex) const;

    /* 페이즈 전환의 다음 구간을 Delay초 뒤에 실행한다 (0 이하면 바로). 타이머는 PhaseTransitionTimerHandle 하나를 이어 쓴다 */
    void SchedulePhaseStep(float Delay, void (UROPBossEncounterComponent::*Step)());

    /* 페이즈 전환 구간 (차례로) : 암전 시작 → 죽은 보스를 없애고 PendingPointIndex의 보스를 스폰 → 암전 끝 */
    void BeginPhaseBlackout();
    void SwapToPendingPhase();
    void EndPhaseBlackout();

    /* 페이즈 전환 암전을 GameState에 기록한다 (복제 → 각 클라이언트의 HUD가 화면을 가린다) */
    void SetPhaseBlackout(bool bBlackout) const;

    /* 보스 액터와 그 AI 컨트롤러를 없앤다 (AI 컨트롤러는 폰이 사라져도 남는다) */
    void DestroyBossActor(AROPMonsterBase* Boss) const;
#pragma endregion

#pragma region [Member Variables]
private:
    /* 페이즈 번호순으로 정리한 스폰 포인트 */
    TArray<TWeakObjectPtr<AROPBossSpawnPoint>> SpawnPoints;

    /* 지금 보스와 그 보스의 스폰 포인트 순번 (SpawnPoints의 인덱스. 보스가 없으면 INDEX_NONE) */
    TWeakObjectPtr<AROPMonsterBase> CurrentBoss;
    int32 CurrentPointIndex = INDEX_NONE;

    /* 보스가 쫓을 대상 (EngageBoss로 받은 플레이어 캐릭터들) */
    TArray<TWeakObjectPtr<AROPCharacterBase>> EngagedTargets;

    /* 대사 묶음(행 이름)별 기록 : 다시 할 수 있는 시각, 지금까지 한 횟수 */
    struct FMonologueRecord
    {
        double NextAllowedTime = 0.0;
        int32 PlayCount = 0;
    };
    TMap<FName, FMonologueRecord> MonologueRecords;

    /* 지금 나오는 대사가 끝나는 시각 (그 전에는 새 대사를 고르지 않는다) */
    double MonologueBusyUntil = 0.0;

    /* 지금 보스가 스킬을 쓴 횟수 (스킬 이름별. 콤보로 이어진 스킬도 센다). 보스가 바뀌면 비운다 */
    TMap<FName, int32> BossSkillUseCounts;

    /* 예약한 대사의 타이머 */
    TArray<FTimerHandle> DelayedMonologueTimers;

    /* 스킬 시작 알림을 구독 중인 보스의 스킬 컴포넌트와 연결 핸들 */
    TWeakObjectPtr<UROPMonsterSkillComponent> BoundBossSkillComponent;
    FDelegateHandle BossSkillStartedHandle;

    /* 사망 태그를 구독 중인 보스의 ASC와 연결 핸들 */
    TWeakObjectPtr<UAbilitySystemComponent> BoundBossAbilitySystemComponent;
    FDelegateHandle BossDeadTagHandle;

    /* 페이즈 전환 대기 중인 다음 포인트 순번(전환 중이 아니면 INDEX_NONE)과 타이머 */
    int32 PendingPointIndex = INDEX_NONE;
    FTimerHandle PhaseTransitionTimerHandle;

protected:
    /* 바닥을 찾을 때 스폰 포인트 위·아래로 살피는 거리 (cm) */
    UPROPERTY(EditDefaultsOnly, Category = "Boss", meta = (ClampMin = "0.0"))
    float FloorTraceUp = 200.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Boss", meta = (ClampMin = "0.0"))
    float FloorTraceDown = 500.0f;

    /* 경기장 가운데 자리(스폰 포인트의 ArenaCenterPoint)를 등록할 모션 워핑 목표 이름.
       몽타주의 Motion Warping 구간에서 이 이름을 쓰면 그 자리로 이동한다 (예 : MT_ArlecchinoP2_Skill_17_New_1) */
    UPROPERTY(EditDefaultsOnly, Category = "Boss")
    FName ArenaCenterWarpTargetName = TEXT("ArenaCenter");

    /* 페이즈 전환 시간 (초). 보스 사망 → [Delay : 죽는 동작을 보여 줌] → 암전 시작 → [Fade : 화면이 어두워짐] → 보스 교체
       → [Hold : 검은 화면 유지] → 밝아짐.
       Fade는 화면 페이드 위젯의 암전 애니메이션(Ani_Blackout_In) 길이와 같아야 한다 (원작 페이드 아웃 0.7초) */
    UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase Transition", meta = (ClampMin = "0.0"))
    float PhaseTransitionDelay = 2.3f;

    UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase Transition", meta = (ClampMin = "0.0"))
    float PhaseBlackoutFadeTime = 0.7f;

    UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase Transition", meta = (ClampMin = "0.0"))
    float PhaseBlackoutHoldTime = 0.5f;
#pragma endregion
};
