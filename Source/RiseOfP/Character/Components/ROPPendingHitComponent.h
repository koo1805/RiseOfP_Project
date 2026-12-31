// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <Components/ActorComponent.h>
#include <GameplayEffectTypes.h>
#include <Character/Defines/ROPHitResult.h>
#include <AbilitySystem/Abilities/Common/ROPGA_HitReact.h>
#include "ROPPendingHitComponent.generated.h"

// 전방 선언
class UROPCharacterMovementComponent;
class UGameplayEffect;

struct FROPSkillHitRow;

// 보류 Hit의 확정 결과
UENUM(BlueprintType)
enum class EROPPendingHitResult : uint8
{
    Hit,                // 그대로 맞음 -> 데미지 적용
    Dodged,             // 피격자 화면에서 회피 구간 -> 데미지 없음
    PerfectGuarded,     // 퍼펙트 가드(패리) 구간 -> 데미지 없음
    Guarded,            // 일반 가드 구간 + 정면 -> 줄어든 데미지 + 스태미나 데미지
    Discarded           // 앞 Hit로 이미 사망 | 기절 -> 버림
};

// 보류 Hit 확정 알림 (서버) : 결과를 공격자 쪽에서 쓰기 위한 자리 (몬스터 콤보의 타격 결과 조건 등)
DECLARE_MULTICAST_DELEGATE_ThreeParams(
    FOnPendingHitResolved,
    const FROPHitResult&        /*HitResult*/,
    const FROPSkillHitRow*      /*SkillHitRow*/,
    EROPPendingHitResult        /*Result*/);

/*  방어 유예(피해 보류) 컴포넌트 (서버 전용, 복제하지 않음)
    몬스터 공격이 플레이어에게 맞으면 데미지를 바로 주지 않고 보류했다가, 피격자 화면에서 공격이 닿은 시각까지 피격자의 입력이 서버에 도착한 뒤 확정

    시각 (방어 구간 기록과 같은 기준, UROPDefenseWindowComponent::GetDefenseTimeNow)
    - M0 (HitTime)   : 서버에서 맞은 순간 피격자의 이동 시각
    - M1 (QueryTime) : M0 + 왕복 지연 = 피격자 화면에서 공격이 닿은 시각 (왕복 지연은 MaxHoldTime까지)
    - 피격자의 이동 시각이 M1을 지나면 확정 -> 이동 패킷이 오지 않으면 서버 시간으로 MaxHoldTime 뒤에 확정
    - 클라이언트 이동 시각이 되돌려지면(240초마다) 보관한 M0 | M1도 같은 양만큼 옮김

    확정은 맞은 순서대로 진행 (앞 히트가 아직이면 뒤 히트도 기다림)

    확정 결과 (우선순위) : 사망 | 기절 > 회피 > 퍼펙트 가드 > 가드 > 피격
    - 방어 구간은 M1 시각 기준으로 조회 (UROPDefenseWindowComponent::WasDefenseActiveAt)
    - 히트 데이터의 무시 플래그가 켜져 있으면 그 방어는 건너뜀
*/
UCLASS( ClassGroup=(ROP), meta=(BlueprintSpawnableComponent) )
class RISEOFP_API UROPPendingHitComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
	// Sets default values for this component's properties
	UROPPendingHitComponent();

protected:
	// Called when the game starts
	virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

public:	
	// Called every frame
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

public:
    // Hit를 보류 목록에 넣음 -> 빈 Spec(데미지 0)도 넣음 : 확정 때 HP 데미지만 건너뛰고 피격 리액션은 그대로
    void AddPendingHit(const FGameplayEffectSpecHandle& SpecHandle, const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    // 가드 피격이 가드 입력으로 끝남 (서버) : 클라이언트의 가드 재개가 도착할 때까지 가드 구간 유지
    void HoldGuardAfterReact();

    // 가드 키를 새로 누름 (서버) : 잠금 중이 아니면 퍼펙트 가드 구간 시작
    void NotifyGuardPressed();

private:
    // 보류중인 Hit 정보
    struct FPendingHit
    {
        FGameplayEffectSpecHandle SpecHandle;
        FROPHitResult HitResult;
        const FROPSkillHitRow* SkillHitRow = nullptr;

        float HitTime = 0.f;         // M0
        float QueryTime = 0.f;       // M1
        double AddedServerTime = 0.0;
    };

    // 확정할 수 있는 히트를 맞은 순서대로 확정
    void ProcessPendingHits();

    // 확정 결과 판단 : 사망 | 기절 > 회피 > 퍼펙트 가드 > 가드 > 피격
    EROPPendingHitResult ResolvePendingHit(const FPendingHit& PendingHit) const;

    // 확정 : 데미지 스펙 적용
    void ConfirmPendingHit(const FPendingHit& PendingHit, bool bTimedOut, double ServerNow);

    // 가드 구간 유지 끝
    void EndGuardHold();

    // 퍼펙트 가드 성공 : 막은 플레이어(소유자)에게 든 무기의 FableGainOnPerfectGuard만큼 페이블을 채움
    void ApplyFableGainOnPerfectGuard(const FPendingHit& PendingHit) const;

    // 퍼펙트 가드 성공 : 쌓인 가드 리게인으로 체력 회복 (든 무기의 GuardRegainPerfectGuardHeal x PerfectGuardRegainHealRatio)
    void RecoverGuardRegainOnPerfectGuard() const;

    // 일반 가드 : 막은 플레이어(소유자)가 든 무기의 내구도를 깎음 (퍼펙트 가드는 닳지 않음)
    void ConsumeWeaponDurabilityOnGuard(const FPendingHit& PendingHit) const;

    // 가드로 잃은 체력만큼 가드 리게인을 쌓고, 시간 감소를 다시 미룸
    void AddGuardRegainOnGuard(float LostHealth) const;

    // 가드하지 못하고 데미지를 받음 : 쌓인 가드 리게인을 모두 잃음
    void ClearGuardRegainOnHit(const FPendingHit& PendingHit) const;

    // 공격자가 가드 각도 안(정면)에 있는지
    bool IsAttackerInGuardAngle(const FPendingHit& PendingHit) const;

    // 그 시각이 가드 키로 연 퍼펙트 가드 구간인지
    bool IsInPerfectGuardWindow(float TimeStamp) const;

    // 퍼펙트 가드 성공 : 잠금 해제 + 줄어든 스태미나 데미지
    void ApplyPerfectGuardedHit(const FPendingHit& PendingHit);

    // 퍼펙트 가드 이펙트/사운드/카메라 흔들림 (모든 클라이언트) : 피격 FX Cue에 퍼펙트 가드(퓨리) 표시를 실어 보냄
    void ExecutePerfectGuardCue(const FPendingHit& PendingHit) const;

    // 일반 가드 이펙트 (모든 클라이언트) : 피격 FX Cue에 가드 표시를 실어 보냄 -> 피격 FX 표의 Guard 행
    // bGuardBroken : 이번 가드로 가드가 깨짐 -> 소리는 소리 표의 GuardBreak 행 (FX는 Guard 행 그대로)
    void ExecuteGuardCue(const FPendingHit& PendingHit, bool bGuardBroken) const;

    // 가드 성공 : 스태미나 데미지 -> 줄어든 HP 데미지, 가드가 깨졌으면 true
    bool ApplyGuardedHit(const FPendingHit& PendingHit) const;

    // 가드 스태미나 데미지 적용 -> 적용한 양 반환
    float ApplyGuardStaminaDamage(const FPendingHit& PendingHit, float StaminaReduction) const;

    // 방어 구간 기록과 같은 기준의 현재 시각
    float GetDefenseTimeNow() const;

    // 소유 플레이어의 왕복 지연 (초) -> 원격 접속이 아니면 0
    float GetOwnerRoundTripTime() const;

    // 클라이언트 이동 시각이 되돌려짐 -> 보관한 M0 | M1을 같은 양만큼 뺌
    void OnClientMoveTimeStampReset(float ResetAmount);

    UROPCharacterMovementComponent* GetOwnerMovementComponent() const;

public:
    // 보류 Hit가 확정될 때마다 알림 (데미지 적용 뒤)
    FOnPendingHitResolved OnPendingHitResolved;

private:
    TArray<FPendingHit> PendingHits;

    FDelegateHandle TimeStampResetHandle;

    FTimerHandle GuardHoldTimerHandle;

    uint8 bGuardHoldOpened : 1 = false;

    // 가드 구간 유지 상한 (초)
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Guard", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float MaxGuardHoldTime = 0.4f;

    // 보류 상한 (초) -> 왕복 지연이 이보다 크면 이 값까지만 보정
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit", meta = (ClampMin = "0.0", ClampMax = "0.5"))
    float MaxHoldTime = 0.2f;

    // 퍼펙트 가드 페이블 충전 GE (Instant, Fable AddBase, SetByCaller Data.Fable.Gain) -> 비워 두면 충전하지 않음
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Fable")
    TSubclassOf<UGameplayEffect> FableGainEffectClass;

    // 가드 리게인이 쌓일 때마다 거는 감소 대기 GE (지속 시간 = 줄어들기 시작할 때까지의 시간, 다시 걸면 처음부터) -> 비워 두면 바로 줄어들기 시작
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Guard Regain")
    TSubclassOf<UGameplayEffect> GuardRegainDecayDelayEffectClass;

    // 가드 각도 : 정면 기준 한쪽 각도 (원작 값은 못 찾음 -> 90도로 시작)
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Guard", meta = (ClampMin = "0.0", ClampMax = "180.0", Units = "deg"))
    float GuardHalfAngle = 90.0f;

    // 가드 스태미나 데미지 기준값 (임시) : 원작은 몬스터마다 다름 (30이 가장 많음)
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Guard", meta = (ClampMin = "0.0"))
    float GuardStaminaDamageBase = 30.0f;

    // 스태미나 소모 GE (Instant, SetByCaller Data.Stat.Player.Stamina) -> GE_ComboStaminaCost
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Guard")
    TSubclassOf<UGameplayEffect> GuardStaminaCostEffectClass;

    // 퍼펙트 가드 구간 시작 | 잠금 끝 (GetDefenseTimeNow 기준)
    float PerfectGuardStartTime = 0.0f;
    float PerfectGuardLockEndTime = 0.0f;

    uint8 bPerfectGuardStarted : 1 = false;
    uint8 bPerfectGuardLocked : 1 = false;

    // 퍼펙트 가드 구간 (초) : 원작 PerfectGuardDuration
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Perfect Guard", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float PerfectGuardDuration = 0.155f;

    // 누른 뒤 다시 시도할 수 없는 시간 (초) : 원작 PerfectGuardLockDuration, 성공하면 바로 풀림
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Perfect Guard", meta = (ClampMin = "0.0", ClampMax = "2.0"))
    float PerfectGuardLockDuration = 0.5f;

    // 퍼펙트 가드의 스태미나 데미지 배율 : 원작 PerfectGuard_Stamina_ReduceRate (계산식은 추정)
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Perfect Guard", meta = (ClampMin = "0.0", ClampMax = "1.0"))
    float PerfectGuardStaminaRatio = 0.5f;

    // 퍼펙트 가드의 가드 리게인 회복 배율 : 원작 PCInfo _guard_regain_perfect_guard_heal_ratio / 10000
    UPROPERTY(EditDefaultsOnly, Category = "Pending Hit|Perfect Guard", meta = (ClampMin = "0.0"))
    float PerfectGuardRegainHealRatio = 0.75f;
};
