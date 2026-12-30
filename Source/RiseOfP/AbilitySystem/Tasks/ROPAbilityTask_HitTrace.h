// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/Tasks/AbilityTask.h"
#include <GameplayTagContainer.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include <Character/Defines/ROPHitResult.h>
#include <Character/Defines/ROPHurtboxQuery.h>
#include "ROPAbilityTask_HitTrace.generated.h"

// 전방 선언
class UROPHurtboxComponent;
class USkeletalMeshComponent;
class UROPAnimNotifyState_HitCheckBase;
class UROPAnimNotifyState_Repulse;

struct FGameplayEventData;
struct FROPSkillHitRow;

// 공격 대상에 맞음 (서버) -> 판정 결과와 히트 데이터 행
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnHitTrace, const FROPHitResult& /* HitResult */, const FROPSkillHitRow* /* SkillHitRow */);
// 판정 구간이 열림 (서버). 맞았는지와 상관없이 구간마다 한 번 (타격 번호, 그 구간의 히트 데이터 행 - 없으면 nullptr)
DECLARE_MULTICAST_DELEGATE_TwoParams(FROPOnHitWindowOpened, int32 /* HitIndex */, const FROPSkillHitRow* /* SkillHitRow */);

/*  공격 판정 태스크 (서버 전용) -> 공격 어빌리티가 시작할 때 하나 만들어 끝날 때까지 유지
    
    흐름
    1. 판정 노티파이가 보낸 Event.HitCheck.Open / Close를 부모 태그 하나로 받음
    2. 구간이 열리면 노티파이와 메시를 보관하고 히트 데이터를 한 번 찾음
    3. 매 틱 열린 구간마다 공격 도형을 계산 -> 주변 대상의 Hurtbox와 판정 진행
    4. 맞으면 FROPHitResult를 만들고 OnHit을 부른다 (데미지/리액션은 어빌리티가 처리)

    중복 처리
    - 그룹 1 이상 : 같은 그룹의 구간이 하나라도 열려 있는 동안 대상당 1회 -> 그룹의 구간이 모두 닫히면 기록을 지움 (같은 그룹을 나중에 다시 쓰는 공격 대비)
    - 그룹 0      : 묶음 없음 / 구간마다 각가 대상 1회 판정
    - 같은 틱에 같은 (그룹, 대상)에 여러 도형이 닿으면 priority 작은 숫자, 같으면 먼저 닿은 것
    - 다단 히트 : 구간의 TickInterval이 0보다 크면 그 간격마다 다시 때림 (MaxCount 0 = 제한 없음)

    대상 필터   : 자기 자신, 같은 팀(IGenericTeamAgentInterface), ASC 없음(NPC), 사망, 기절(bIgnoreDownedTargets), Hurtbox가 없거나 꺼짐
    벽 차단    : 공격자 캡슐 중심 -> 맞은 점 사이가 지형/벽/소품에 막히면 그 히트는 버림 (bCheckOcclusion, TargetOcclusion 채널)
    무적       : 대상이 State.Invulnerable.Dodge면 행의 ShouldIgnoreDodge (퓨리 포함), 그 밖의 State.Invulnerable이면 bIgnoreInvincible이 true일 때만 맞음 (기록 안 남김)
    서브스텝    : 지난 틱 -> 이번 틱 이동이 도형 두께보다 크면 사이를 칸으로 나눠 앞 칸 -> 다음 칸 Sweep (구·캡슐, 틈 없음 / Box는 칸마다 겹침)
                 칸 수는 호를 직선으로 나누는 수 (최대 MaxSubstepCount칸, UseSweepTest 구간은 제외)

    ##아직 없는 것 : 서버 리와인드
 */
UCLASS()
class RISEOFP_API UROPAbilityTask_HitTrace : public UAbilityTask
{
	GENERATED_BODY()

public:
    UROPAbilityTask_HitTrace(const FObjectInitializer& ObjectInitializer);

public:
    static UROPAbilityTask_HitTrace* CreateHitTraceTask(UGameplayAbility* OwingAbikity);

protected:
    virtual void Activate() override;
    virtual void TickTask(float DeltaTime) override;
    virtual void OnDestroy(bool bInOwnerFinished) override;

public:
    // 공격이 목표에 맞음 (서버)
    FROPOnHitTrace OnHit;

    // 판정 구간이 열림 (서버) -> 스태미나 소모처럼 "휘두른 순간"에 할 일을 여기에 연결
    // 노티파이가 아니라 값(타격 번호, 히트 데이터 행)을 넘기므로 판정 노티파이 종류가 바뀌어도 받는 쪽은 그대로
    FROPOnHitWindowOpened OnWindowOpened;

    // 기절한 대상을 때릴건지 여부 플래그
    uint8 bIgnoreDownedTargets : 1 = true;

    // 벽 너머 대상은 맞지 않게 할지 여부 플래그
    uint8 bCheckOcclusion : 1 = true;

    // 후보 대상 거리 여유 (cm) -> 공격 도형 크기 + this 값 (이 범위 안에 있어야 Hurtbox 검사)
    float CandidateDistance = 300.0f;

    // 서브스텝 최대 칸 수 (이번 틱 도형 포함, 1 = 서브스텝 없음) -> 칸 사이는 Sweep이라 틈과는 무관, 호에 얼마나 가깝게 따라갈지만 정함
    int32 MaxSubstepCount = 4;

    // 서브스텝 한 칸에 허용하는 이동 거리 = 도형 두께(구/캡슐 : 반지름 | Box : 가장 짧은 축의 반 크기) X SubstepLengthScale
    float SubstepLengthScale = 1.0f;

private:
    // 열려 있는 판정 구간 하나 (노티파이 하나)
    struct FActiveWindow
    {
        TWeakObjectPtr<const UROPAnimNotifyState_HitCheckBase> Notify;
        TWeakObjectPtr<const USkeletalMeshComponent> Mesh;

        // 구간 번호 (열릴 때마다 새 값)
        int32 WindowId = INDEX_NONE;

        // 이 구간을 연 몽타주 재생 번호(몽타주가 아니면 INDEX_NONE) -> 닫힘 신호가 안 온 구간을 찾을 때 사용
        int32 MontageInstanceId = INDEX_NONE;

        // 히트 데이터 행 (구간 시작 때 한 번 찾음, 없으면 nullptr)
        const FROPSkillHitRow* SkillHitRow = nullptr;

        // 상대 팀을 맞힐 수 있는 히트인지 (히트 데이터 HostileType) -> false면 구간만 열고 판정/기록 안 함 (Dash_Fall_Col 등)
        bool bHitsOpponent = true;

        // 이전 틱의 공격 도형 (Sweep용)
        TArray<FROPHitCheckWorldShape> PrevShapes;

        // 이전 틱의 몽타주 위치(초, 아직 판정 전이면 음수)와 메시 위치
        float PrevPosition = -1.0f;
        FTransform PrevComponentTransform = FTransform::Identity;

        // 노티파이의 시작/끝 몽타주 위치(초, 몽타주가 아니면 음수)
        float StartPosition = -1.0f;
        float EndPosition = -1.0f;

        // 닫힘 신호를 받음 -> 마지막 이동분을 판정하고 지움
        bool bClosing = false;

        // 닫히면서 히트 기록이 지워짐 -> 마지막 판정은 ClosedTargets로 중복을 막음
        bool bRecordsClosed = false;
        TArray<TWeakObjectPtr<AActor>> ClosedTargets;
    };

    // 이미 때린 기록
    struct FHitRecord
    {
        // 그룹 1 이상이면 그룹, 0이면 구간 번호로 구분
        int32 HitGroup = 0;
        int32 WindowId = INDEX_NONE;

        TWeakObjectPtr<AActor> Target;

        double LastHitTime = 0.0;
        int32 HitCount = 0;
    };

    // 이번 틱에 닿은 후보 (같은 그룹/대상끼리 하나만 고른 뒤 확정)
    struct FPendingHit
    {
        int32 WindowIndex = INDEX_NONE;
        TWeakObjectPtr<AActor> Target;
        TWeakObjectPtr<UROPHurtboxComponent> Hurtbox;
        FROPHurtboxQueryHit QueryHit;

        // 이번 틱 공격 도형의 이동 (지난 틱 중심 -> 이번 틱 중심, 지난 도형이 없으면 0 -> 휘두른 방향을 기준으로 피격방향에 사용
        FVector AttackMove = FVector::ZeroVector;
    };

    // 벽 튕김 검사 (Repulse 노티파이가 시작시킴, 한 번에 하나)
    struct FRepulseCheck
    {
        TWeakObjectPtr<const UROPAnimNotifyState_Repulse> Notify;
        double EndTime = 0.0;

        // 지난 틱의 날 위치
        FVector PrevStart = FVector::ZeroVector;
        FVector PrevEnd = FVector::ZeroVector;
    };

private:
    // 판정 노티파이 이벤트 (Event.HitCheck.Open / Close)
    void OnHitCheckEvent(FGameplayTag EventTag, const FGameplayEventData* Payload);

    void OpenWindow(const UROPAnimNotifyState_HitCheckBase* Notify, const USkeletalMeshComponent* Mesh);
    // bImmediate = false : 닫힘 표시만 하고, 다음 TickTask에서 마지막 이동분까지 판정한 뒤 지움
    // bImmediate = true  : 바로 지움 (몽타주가 끊겼거나 같은 구간이 다시 열린 경우)
    void CloseWindow(const UROPAnimNotifyState_HitCheckBase* Notify, const USkeletalMeshComponent* Mesh, bool bImmediate = false);

    // 몽타주가 끝났거나 다른 몽타주에 밀려났는데 닫히지 않은 구간을 닫음 (이런 재생은 노티파이가 Close를 보내지 않음)
    void CloseStaleWindows();

    // 벽 튕김 검사 시작 (CheckTime : 검사 시간(초) = Repulse 노티파이 구간 길이)
    void StartRepulseCheck(const UROPAnimNotifyState_Repulse* Notify, float CheckTime);

    // 지난 틱 -> 이번 틱에 날이 지나간 자리를 검사 -> 튕겼으면 true (공격이 끊기므로 이번 틱 판정은 안 함)
    bool TickRepulseCheck();

    // 구간을 연 몽타주 재생이 끝났거나 밀려났는지 여부 반환 함수
    static bool IsWindowStale(const FActiveWindow& Window);

    // 때릴 수 있는 대상인지 확인하는 함수 -> Hurtbox반환 없으면 nullptr
    //UROPHurtboxComponent* GetHittableHurtbox(AActor* Target) const;

    // 공격자와 맞은 점 사이가 지형/벽/소품에 막혔는지 확인하는 함수
    //bool IsBlockedByWall(const AActor* Attacker, const AActor* Target, const FVector& HitPoint, FHitResult& OutBlockHit) const;

    // 대상이 무적이라 이 Hit를 버려야 하는지 여부 반환 함수
    //bool IsTargetInvulnerable(const AActor* Target, const FROPSkillHitRow* SkillHitRow, const TCHAR*& OutReason) const;

    // 이 구간에서 대상을 (다시) 때릴 수 있는지 (중복 / 다단 히트)
    bool CanHitAgain(const FActiveWindow& Window, const AActor* Target, double Now) const;

    // 때린 기록 추가 / 갱신
    void RecordHit(const FActiveWindow& Window, AActor* Target, double Now);

    // 기록 위치 찾기 (그룹 1 이상 = 그룹+대상, 그룹 0 = 구간+대상) -> 없으면 INDEX_NONE
    int32 FindHitRecordIndex(int32 HitGroup, int32 WindowId, const AActor* Target) const;

    // 확정된 히트로 FROPHitResult를 만듬
    FROPHitResult MakeHitResult(const FActiveWindow& Window, const FPendingHit& PendingHit, double Now) const;

private:
    TArray<FActiveWindow> ActiveWindows;
    TArray<FHitRecord> HitRecords;

    FRepulseCheck RepulseCheck;

    int32 NextWindowId = 0;

    FDelegateHandle HitCheckEventHandle;
};
