// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include <Chaos/ChaosEngineInterface.h>
#include "ROPGameplayCueNotify_HitFx.generated.h"

/*
 * 피격 큐 (GameplayCue.Character.HitFx) : 맞았을 때의 연출을 큐 하나로 — 타격 지점의 FX + 소리 + 맞은 캐릭터의 움찔
 *
 * 타격이 확정될 때 서버가 맞은 캐릭터의 ASC에서 실행한다 (그대로 맞음 : UROPGA_HitReact::ExecuteHitCue, 가드 · 퍼펙트 가드 : UROPPendingHitComponent::ExecuteGuardCue · ExecutePerfectGuardCue).
 *
 * FX : 각 클라이언트가 피격 FX 표(UROPFxSubsystem)를 보고 띄울 FX를 스스로 고른다. 서버가 보내는 것은 조건뿐이다.
 *  - Location             : 맞은 지점
 *  - Normal               : 맞은 지점 -> 공격 쪽 방향. FX의 +X가 이 방향을 향한다 (맞은 표면에서 튀어나오는 방향)
 *  - GameplayEffectLevel  : 세기 (EROPHitFxLevel, 히트 데이터 HitFxLevel)
 *  - AggregatedSourceTags : 공격 종류(Damage.Type.Physical.*) / 막았으면 HitFx.Event.Guard(가드가 깨졌으면 + Guard.Break : 소리만 GuardBreak 행) · PerfectGuard · PerfectGuard.Fury / FX 없이 움찔만이면 HitFx.Option.NoFx
 *  - Instigator           : 공격자
 *  - EffectContext        : 무기 전용 FX·소리가 있는 타격에만 FROPGameplayEffectContext (SkillHitRowName = 히트 데이터 행 이름)
 *  맞은 쪽 재질과 맞은 쪽이 플레이어인지는 클라이언트가 그 캐릭터에서, 공격자 무기 재질은 공격자가 든 무기 액터에서 직접 읽는다.
 *
 * 소리 : FX와 같은 조건으로 피격 소리 표(UROPFxSubsystem::FindHitSound)에서 하나를 골라 맞은 지점에서 낸다. FX를 띄우지 않는 타격(HitFx.Option.NoFx)은 소리도 없다.
 *  이 타격으로 쓰러졌으면(HitFx.Option.Dead) 막타 소리(Dead 행)를 그 위에 겹쳐 낸다.
 *
 * 움찔 : AggregatedSourceTags에 HitFx.Option.Additive가 있을 때만 UROPAnimInstance::PlayHitAdditive
 *  - NormalizedMagnitude = 오른쪽, RawMagnitude = 앞 (BS_Endure 축). 재생 속도는 1
 *  (예전에는 GameplayCue.Character.HitAdditive 큐가 따로 맡았다. 타격당 큐를 하나로 줄이려고 합침)
 *
 * 큐 매니저는 블루프린트 큐만 찾으므로 이 클래스를 부모로 한 BP(BP_GC_Character_HitFx)를 콘텐츠에 둔다. 큐 태그는 BP에서 지정.
 * 퍼펙트 가드(퓨리 포함)도 이 큐다 : FX·소리는 표의 PerfectGuard / FuryAttack 행, 막은 본인 화면만 카메라 흔들림(UROPFxSettings 경로).
 * 예전 전용 큐(GameplayCue.Character.PerfectGuard, .Fury)는 더 이상 실행하지 않는다.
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

    /* 캐릭터 몸의 재질 표면 (몸 메시의 피직스 머티리얼). 모르면 SurfaceType_Default */
    static EPhysicalSurface GetBodySurface(const AActor* Actor);

    /* 공격자가 든 무기의 재질 표면 (AROPWeaponBase::WeaponPhysicalMaterial). 무기가 없거나 지정하지 않았으면 SurfaceType_Default */
    static EPhysicalSurface GetWeaponSurface(const AActor* Attacker);
};
