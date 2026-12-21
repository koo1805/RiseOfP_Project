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
    /* 발동 조건 : 지금 상태로 고를 시작 동작의 필요 칸이 있어야 한다.
       발동 전(PreActivate에서 일반 공격을 끊기 전)에 검사해야 칸이 없을 때 일반 공격이 끊기지 않는다 */
    virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, OUT FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

    /* 시작 동작을 고른 뒤 그 동작의 필요 칸이 없으면 NAME_None (발동 취소). CheckCost와 같은 검사를 한 번 더 한다 */
    virtual FName ResolveStartAction(const FGameplayEventData* TriggerEventData, const FROPComboData& ComboData, const FGameplayTagContainer& OwnerTags) const override;

    /* 스태미나에 더해 다음 동작의 필요 칸을 검사한다 */
    virtual bool CanAdvanceToLink(const FROPComboLink& Link) const override;

private:
    /* 지금 페이블로 이 동작의 필요 칸(Fable Cost의 RequireUnits)을 채우는지. 비용 속성이 없으면 true.
       발동 전(CDO)에도 불리므로 넘겨받은 ActorInfo만 쓴다 */
    bool HasFableUnitsFor(const FGameplayAbilityActorInfo* ActorInfo, const FName& ActionName) const;
};
