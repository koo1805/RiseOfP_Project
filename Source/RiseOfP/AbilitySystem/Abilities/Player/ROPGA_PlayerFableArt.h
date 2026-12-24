// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Player/ROPGA_PlayerComboAttack.h>
#include "ROPGA_PlayerFableArt.generated.h"

/**
 * 플레이어 페이블아츠 Ability (원작 Frenzy 스킬)
 *
 * 플레이어 콤보 공격과 같은 방식으로 돌고, 읽는 콤보 표만 다르다 (액션 그룹 ComboTables[Combo.FableArt]).
 *  - 입력 : Input.Ability.FableArt (F). 가드 키를 누른 채면 손잡이, 아니면 날 (콤보 표 Starts의 RequiredTag로 고른다)
 *  - 연속 : 실행 중 같은 입력 + 적용 구간 InputWindow.Apply.FableArt → 다음 타
 *  - 일반 공격·회피·착지 중에도 그 몽타주의 InputWindow.Apply.FableArt 구간이 열려 있으면 끊고 시작한다
 *
 * 칸 비용 (동작 속성 Fable Cost)
 *  - 검사 : 시작할 때와 다음 타로 넘어갈 때, 그 동작의 RequireUnits만큼 찬 칸이 있어야 한다 (조작 중인 클라이언트와 서버 각각)
 *  - 차감 : 몽타주의 "Consume Fable (ROP)" 노티파이 시점에 서버가 뺀다 (원작 ConsumeFrenzyUnit) — 노티파이는 아직 없음
 *
 * 페이블아츠 타격의 페이블 충전은 히트 데이터 FableGainRatio를 따른다 (원작 페이블아츠 히트 행은 모두 0 = 충전 안 함)
 */
UCLASS()
class RISEOFP_API UROPGA_PlayerFableArt : public UROPGA_PlayerComboAttack
{
    GENERATED_BODY()

public:
    UROPGA_PlayerFableArt();

protected:
    /* 발동 조건 : 날(Input.Ability.FableArt) / 손잡이(Input.Ability.FableHandle) 중 하나라도 시작할 수 있어야 한다.
       여기서는 어느 입력인지 모르므로 대강만 거른다 (입력별 검사는 ShouldAbilityRespondToEvent) */
    virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

    /* 발동 조건 (입력별) : 누른 입력과 직전 동작으로 고를 시작 동작이 있고 그 동작의 필요 칸이 있어야 한다.
       발동 전(PreActivate에서 일반 공격을 끊기 전)에 검사해야 칸이 없을 때 일반 공격이 끊기지 않는다 */
    virtual bool ShouldAbilityRespondToEvent(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayEventData* Payload) const override;

    /* 입력과 직전 동작(끊고 들어온 공격)으로 시작 동작을 고른다. 그 동작의 필요 칸이 없으면 NAME_None (발동 취소) */
    virtual FName ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const override;

    /* 서버 : 표식 기폭 이벤트(Event.Ability.Mark.Detonate)를 받기 시작한다 */
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

    /* 스태미나에 더해 다음 동작의 필요 칸을 검사한다 */
    virtual bool CanAdvanceToLink(const FROPComboLink& Link) const override;

    /*
     * 누르고 있기 페이블 (변형 대검 차지 스매시). 키를 누르고 있을 때 계속 모을지 정한다.
     *  - 다음 단계가 있는 동작 (모으기 1·2) : 그 단계로 갈 칸이 있을 때만 계속 모은다. 칸이 모자라면 지금 차지 연결(발사)로 넘어간다.
     *  - 다음 단계가 없는 동작 (모으기 3)   : 키를 누르는 동안 계속 모은다.
     * "다음 단계" = 현재 동작의 몽타주 끝 연결 중 첫 번째.
     * 원작 모으기 몽타주의 확인 명령(check_frenzy) 시각에 놓은 차지 구간에서 판단한다 (그 시각의 자세가 발사 애니의 첫 자세와 같다).
     */
    virtual bool ShouldKeepCharging(const FROPComboLink& ChargeLink) const override;

    /* 타격이 들어간 직후 (서버) : 부모의 처리(페이블 충전)에 더해 맞은 대상에게 표식을 남긴다 */
    virtual void OnHitDamageApplied(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) override;

private:
    /*
     * 표식 남기기 (서버)
     *  - 그 타격의 히트 행에 지정된 GE(OnHitTargetEffect)를 맞은 대상에게 건다. 지정이 없는 타격은 아무것도 하지 않는다.
     *  - 스펙은 공격자 ASC에서 만든다 : GE의 Instigator가 공격자라 "누가 건 표식인지" 구분된다 (3인 협동).
     *  - 중첩은 GE 에셋의 Stacking 설정이 정한다 (장미 표식 : 건 사람별 1개, 다시 맞으면 지속 시간 갱신).
     */
    void ApplyHitMark(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow);

    /* 기록해 둔 표식이 아직 살아 있으면 그 효과, 지속 시간이 끝났거나 대상이 사라졌으면 nullptr */
    const FActiveGameplayEffect* FindActiveMark(const FActiveGameplayEffectHandle& Handle) const;

    /* 내가 건 그 표식(표식 GE가 부여하는 태그)이 지금 살아 있는 대상이 하나라도 있는지 (서버). 조회만 한다 */
    bool HasLiveMark(const FGameplayTag& MarkTag) const;

    /* 사라진 표식의 기록을 지운다 (서버, 표식을 새로 남길 때) */
    void RemoveExpiredMarks();

    /*
     * 표식 기폭 (서버, 몽타주의 "Detonate Mark (ROP)" 노티파이 시점)
     *  - 노티파이가 가리키는 표식이 살아 있는 대상마다 : 그 대상의 조준점을 중심으로 반경 안의 적을 찾아 타격을 적용하고 표식을 지운다.
     *  - 표식이 붙은 대상 자신은 반경과 상관없이 맞는다. 한 적이 여러 폭발에 겹치면 폭발마다 맞는다 (원작 : 표식마다 따로 터진다).
     *  - 타격 적용은 평소 타격과 같은 경로(ApplyHitDamage)를 쓴다 : 피해 계산, 피격 리액션, 사망 처리가 그대로 따라온다.
     */
    void DetonateMarks(const class UROPAnimNotify_DetonateMark* Notify);

    /* 폭발 하나 : Center에서 반경 Radius 안의 적(과 표식 대상 자신)에게 타격을 적용한다 */
    void ApplyMarkExplosion(AActor* MarkedTarget, const FVector& Center, float Radius, const FName& SkillHitRowName, const FROPSkillHitRow* SkillHitRow);

    UFUNCTION()
    void OnDetonateMarkEvent(FGameplayEventData Payload);

protected:
    /* 표식이 있어야 갈 수 있는 몽타주 끝 연결은 서버가 정한다 (콤보 표의 연결에 FROPMarkComboLinkExtension이 붙은 것) */
    virtual bool IsServerDecidedLink(const FROPComboLink& Link) const override;
    virtual bool CheckServerLinkCondition(const FROPComboLink& Link) const override;

private:
    /* 서버 : 내가 건 표식 GE들. 이 어빌리티 인스턴스는 발동마다 다시 쓰이므로(InstancedPerActor) 발동이 끝나도 남는다
       (1타만 치고 끝낸 뒤 다시 시작해도 앞서 남긴 표식을 기억한다). 지속 시간이 끝났거나 대상이 사라진 것은 확인할 때 지운다 */
    TArray<FActiveGameplayEffectHandle> MarkEffectHandles;

    /* 서버 : 표식을 터뜨리는 중. 폭발의 타격도 평소 타격과 같은 경로(OnHitDamageApplied)를 지나므로, 이 동안에는 표식을 새로 남기지 않는다
       (손잡이 페이블은 타격과 기폭이 같은 동작이라, 막지 않으면 터뜨린 직후 폭발이 표식을 다시 건다) */
    bool bDetonatingMarks = false;

private:
    /* 지금 페이블로 이 동작의 필요 칸(Fable Cost의 RequireUnits)을 채우는지. 비용 속성이 없으면 true.
       발동 전(CDO)에도 불리므로 넘겨받은 ActorInfo만 쓴다 */
    bool HasFableUnitsFor(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const;
};
