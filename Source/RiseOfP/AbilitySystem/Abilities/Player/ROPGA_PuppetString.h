// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <AbilitySystem/Abilities/Player/ROPGA_PlayerLegionArm.h>
#include <Character/Defines/ROPHitResult.h>
#include "ROPGA_PuppetString.generated.h"

class AROPLegionArm_PuppetString;

/**
 * 퍼펫 스트링 Ability (원작 SK_PC_Arm_WireAction)
 *
 * 동작을 이어 가는 방식은 다른 리전암과 같고, 발사 몽타주의 노티파이가 보내는 Event.Ability.LegionArm.LaunchWire에서 줄을 쏜다.
 * 조작 중인 클라이언트와 서버가 각자 자기 몽타주에서 이벤트를 받아 쏘므로 본인 화면에는 지연 없이 나간다.
 *
 * 명중 : 서버가 쏘는 순간에 정한다. 줄이 지나가는 길에서 가장 먼저 닿는 적이 맞는다 (벽 뒤는 닿지 않는다).
 *  - 맞음   : 확장(FROPWireHitComboLinkExtension)이 붙은 몽타주 끝 연결로 정해 클라이언트에 바로 알린다. 피해는 갈고리가 닿는 시각에 준다
 *  - 빗나감 : 확장이 없는 연결(실패 동작)로 간다
 * 클라이언트도 같은 방법으로 찾지만 자기 화면의 갈고리를 보내는 데만 쓴다.
 *
 * 게이지는 맞든 빗나가든 쏘는 순간에 뺀다.
 */
UCLASS()
class RISEOFP_API UROPGA_PuppetString : public UROPGA_PlayerLegionArm
{
    GENERATED_BODY()

protected:
    virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

    /* 줄이 맞았을 때만 가는 연결은 서버가 정한다 */
    virtual bool IsServerDecidedLink(const FROPComboLink& Link) const override;
    virtual bool CheckServerLinkCondition(const FROPComboLink& Link) const override;

private:
    UFUNCTION()
    void OnLaunchWireEvent(FGameplayEventData Payload);

    /* 이 대상을 끌어올 수 있는지 : 끌려오는 몬스터이고, 죽었거나 다른 사람에게 끌려가는 중이 아니다 */
    static bool CanPullTarget(const AActor* Target);

    /* 서버 : 갈고리가 대상에 닿았다. 피해와 피격 리액션을 주고, 끌어올 수 있으면 끌어온다 */
    UFUNCTION()
    void OnWireArrived();

    /* 장착한 퍼펫 스트링 액터. 아직 복제되지 않았거나 다른 팔이면 nullptr */
    AROPLegionArm_PuppetString* GetPuppetStringArm() const;

    /* 줄을 쏠 방향 : 잠근 대상 -> 정면 AimAssistHalfAngle 안의 가장 가까운 적 -> 정면 */
    FVector ResolveWireDirection(const AROPLegionArm_PuppetString& Arm) const;

    /* 그 방향으로 쏜 줄이 닿는 곳을 구한다. 적에게 맞으면 OutHit을 채우고 true */
    bool TraceWire(const AROPLegionArm_PuppetString& Arm, const FVector& Direction, FVector& OutEndLocation, FROPHitResult& OutHit) const;

protected:
    /* 맞았을 때 쓰는 히트 데이터 행 (원작 와이어 액터의 Attached) */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString")
    FName WireHitRowName = TEXT("Hit_PC_Arm_WireAction_Attached");

    /* 잠근 대상이 없을 때 정면에서 이 각도(도) 안의 적을 겨눈다 (원작 조준 보정 20) */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0", ClampMax = "90"))
    float AimAssistHalfAngle = 20.f;

    /* 줄의 판정 반지름 (cm). 원작 값을 몰라 정한 값 */
    UPROPERTY(EditDefaultsOnly, Category = "PuppetString", meta = (ClampMin = "0"))
    float WireRadius = 15.f;

private:
    /* 서버 : 이번에 쏜 줄이 맞았는지와 맞은 정보. 갈고리가 닿을 때 꺼내 쓴다 */
    bool bWireHit = false;

    FROPHitResult PendingWireHit;
};
