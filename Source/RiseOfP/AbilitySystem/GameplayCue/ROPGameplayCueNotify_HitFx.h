// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "ROPGameplayCueNotify_HitFx.generated.h"

/*
 * 피격 큐 (GameplayCue.Character.HitFx) : 맞았을 때의 연출을 큐 하나로 — 타격 지점의 FX + 맞은 캐릭터의 움찔
 *
 * 타격이 확정될 때 서버가 맞은 캐릭터의 ASC에서 실행한다 (그대로 맞음 : UROPGA_HitReact::ExecuteHitCue, 가드 : UROPPendingHitComponent::ExecuteGuardCue).
 *
 * FX : 각 클라이언트가 피격 FX 표(UROPFxSubsystem)를 보고 띄울 FX를 스스로 고른다. 서버가 보내는 것은 조건뿐이다.
 *  - Location             : 맞은 지점
 *  - Normal               : 맞은 지점 -> 공격 쪽 방향. FX의 +X가 이 방향을 향한다 (맞은 표면에서 튀어나오는 방향)
 *  - GameplayEffectLevel  : 세기 (EROPHitFxLevel, 히트 데이터 HitFxLevel)
 *  - AggregatedSourceTags : 공격 종류(Damage.Type.Physical.*) / 막았으면 HitFx.Event.Guard / FX 없이 움찔만이면 HitFx.Option.NoFx
 *  맞은 쪽 재질과 맞은 쪽이 플레이어인지는 클라이언트가 그 캐릭터에서 직접 읽는다.
 *
 * 움찔 : AggregatedSourceTags에 HitFx.Option.Additive가 있을 때만 UROPAnimInstance::PlayHitAdditive
 *  - NormalizedMagnitude = 오른쪽, RawMagnitude = 앞 (BS_Endure 축). 재생 속도는 1
 *  (예전에는 GameplayCue.Character.HitAdditive 큐가 따로 맡았다. 타격당 큐를 하나로 줄이려고 합침)
 *
 * 큐 매니저는 블루프린트 큐만 찾으므로 이 클래스를 부모로 한 BP(BP_GC_Character_HitFx)를 콘텐츠에 둔다. 큐 태그는 BP에서 지정.
 * 퍼펙트 가드는 아직 이 큐가 아니라 전용 큐(GameplayCue.Character.PerfectGuard)가 맡는다.
 */
UCLASS()
class RISEOFP_API UROPGameplayCueNotify_HitFx : public UGameplayCueNotify_Static
{
    GENERATED_BODY()

public:
    virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

private:
    /* 큐에 실려 온 태그에서 공격 종류 이름 (Slash / Strike / Pierce). 없으면 None */
    static FName GetAttackName(const FGameplayTagContainer& SourceTags);

    /* 맞은 캐릭터의 재질 이름 (몸 메시의 피직스 머티리얼 표면 -> UROPFxSettings 이름표). 모르면 None */
    static FName GetVictimSurfaceName(const AActor* Victim);
};
