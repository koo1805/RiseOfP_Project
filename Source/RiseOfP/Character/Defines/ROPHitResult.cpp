#include "ROPHitResult.h"
#include <Character/Defines/ROPHurtboxQuery.h>

#include <GameFramework/Actor.h>
#include <GameplayEffectTypes.h>

void FROPHitResult::SetFromQueryHit(const FROPHurtboxQueryHit& QueryHit)
{
    HitBone = QueryHit.BoneName;
    ImpactPoint = QueryHit.ImpactPoint;
    DirectionToAttack = QueryHit.DirectionToAttack;
    AttackCenter = QueryHit.AttackCenter;
    SweepTime = QueryHit.SweepTime;
}

bool FROPHitResult::GetAttackOrigin(FVector& OutOrigin) const
{
    if (ProjectileOrigin.IsSet())
    {
        OutOrigin = ProjectileOrigin.GetValue();
        return true;
    }

    if (const AActor* AttackerActor = Attacker.Get())
    {
        OutOrigin = AttackerActor->GetActorLocation();
        return true;
    }

    return false;
}

void FROPHitResult::SetCueParameters(FGameplayCueParameters& OutParameters) const
{
    OutParameters.Location = ImpactPoint;
    OutParameters.Normal = DirectionToAttack;
    OutParameters.EffectCauser = Attacker.Get();

    if (false == ProjectileOrigin.IsSet())
    {
        OutParameters.Instigator = Attacker.Get();
        return;
    }

    // HitFx Cue는 Instigator가 있으면 그 위치를 향함 -> 투사체는 비워 두고 Normal로 방향을 보냄
    const FVector ToOrigin = (ProjectileOrigin.GetValue() - ImpactPoint).GetSafeNormal2D();
    if (false == ToOrigin.IsNearlyZero())
    {
        OutParameters.Normal = ToOrigin;
    }

}
