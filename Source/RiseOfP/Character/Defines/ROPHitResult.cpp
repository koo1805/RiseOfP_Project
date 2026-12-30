#include "ROPHitResult.h"
#include <Character/Defines/ROPHurtboxQuery.h>

void FROPHitResult::SetFromQueryHit(const FROPHurtboxQueryHit& QueryHit)
{
    HitBone = QueryHit.BoneName;
    ImpactPoint = QueryHit.ImpactPoint;
    DirectionToAttack = QueryHit.DirectionToAttack;
    AttackCenter = QueryHit.AttackCenter;
    SweepTime = QueryHit.SweepTime;
}
