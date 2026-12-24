#include "AbilitySystem/ROPHitTarget.h"
#include <Character/Components/ROPHurtboxComponent.h>
#include <Character/Defines/ROPHitResult.h>
#include <Data/HitZone/ROPHitZoneData.h>
#include <Data/SkillHit/ROPSkillHitRow.h>
#include <FunctionLibrary/ROPCommonFunctionLibrary.h>
#include <GlobalDefines/ROPCollisionDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>

#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>
#include <Components/PrimitiveComponent.h>
#include <Engine/HitResult.h>
#include <Engine/World.h>

bool ROPHitTarget::CanHitOpponent(const FROPSkillHitRow* SkillHitRow)
{
    if (nullptr == SkillHitRow)
    {
        return true;
    }

    // 처형 전용(FatalOnly)/아군(Friend)/자기 자신(Self)은 판정 안 함
    switch (SkillHitRow->HostileType)
    {
    case EROPHitHostileType::Enemy:
    case EROPHitHostileType::All:
    case EROPHitHostileType::AllAndSelf:
        return true;
    default:
        return false;
    }
}

UROPHurtboxComponent* ROPHitTarget::GetHittableHurtbox(const AActor* Attacker, FGenericTeamId AttackerTeam, const AActor* Target, bool bIgnoreDowned)
{
    if (nullptr == Target || Target == Attacker)
    {
        return nullptr;
    }

    // 같은 팀 제외
    if (AttackerTeam == FGenericTeamId::GetTeamIdentifier(Target))
    {
        return nullptr;
    }

    // ASC가 없으면 제외 (NPC, PlayerState 연결 전)
    const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC)
    {
        return nullptr;
    }

    // 사망 / 기절 제외
    if (TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Dead))
    {
        return nullptr;
    }

    if (bIgnoreDowned && TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Downed))
    {
        return nullptr;
    }

    // Hurtbox가 없거나 꺼져 있으면 제외
    UROPHurtboxComponent* Hurtbox = Target->FindComponentByClass<UROPHurtboxComponent>();
    if (nullptr == Hurtbox || false == Hurtbox->IsHurtboxEnabled())
    {
        return nullptr;
    }

    return Hurtbox;
}

bool ROPHitTarget::IsTargetInvulnerable(const AActor* Target, const FROPSkillHitRow* SkillHitRow, const TCHAR*& OutReason)
{
    OutReason = nullptr;

    const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
    if (nullptr == TargetASC || false == TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Invulnerable))
    {
        return false;
    }

    // 히트 데이터가 없으면 무시 플래그 없음으로 봄
    const bool bIgnoreDodge = (nullptr != SkillHitRow) && SkillHitRow->ShouldIgnoreDodge();
    const bool bIgnoreInvincible = (nullptr != SkillHitRow) && SkillHitRow->bIgnoreInvincible;

    // 회피 무적 (회피 몽타주의 Defense Window 구간)
    if (false == bIgnoreDodge && TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Invulnerable_Dodge))
    {
        OutReason = TEXT("Dodge");
        return true;
    }

    // 그 외의 무적
    if (false == bIgnoreInvincible)
    {
        for (const FGameplayTag& OwnedTag : TargetASC->GetOwnedGameplayTags())
        {
            if (OwnedTag.MatchesTag(ROPGameplayTags::State_Invulnerable) && false == OwnedTag.MatchesTag(ROPGameplayTags::State_Invulnerable_Dodge))
            {
                OutReason = TEXT("Invincible");
                return true;
            }
        }
    }

    return false;
}

bool ROPHitTarget::IsBlockedByWall(const UWorld* World, const FVector& Start, const FVector& HitPoint, const AActor* Attacker, const AActor* Target, FHitResult& OutBlockHit)
{
    if (nullptr == World)
    {
        return false;
    }

    // 공격자, 공격자에 붙은 액터, 목표는 처음부터 제외
    FCollisionQueryParams Params(SCENE_QUERY_STAT(ROPHitTargetOcclusion), false, Attacker);
    if (nullptr != Attacker)
    {
        TArray<AActor*> AttachedActors;
        Attacker->GetAttachedActors(AttachedActors, true, true);
        Params.AddIgnoredActors(AttachedActors);
    }
    Params.AddIgnoredActor(Target);

    // 게임에서 보이지 않는 콜리전(Blocking Volume, 숨긴 프록시 등)은 막지 않음
    constexpr int32 MaxRetrace = 4;

    for (int32 Attempt = 0; Attempt <= MaxRetrace; ++Attempt)
    {
        if (false == World->LineTraceSingleByChannel(OutBlockHit, Start, HitPoint, ROPCollision::TargetOcclusion, Params))
        {
            return false;
        }

        UPrimitiveComponent* HitComponent = OutBlockHit.GetComponent();
        const AActor* HitActor = OutBlockHit.GetActor();
        const bool bHiddenBlocker =
            (nullptr != HitComponent && (false == HitComponent->IsVisible() || HitComponent->bHiddenInGame)) ||
            (nullptr != HitActor && HitActor->IsHidden());

        if (false == bHiddenBlocker || nullptr == HitComponent)
        {
            return true;
        }

        Params.AddIgnoredComponent(HitComponent);
    }

    return false;
}

void ROPHitTarget::SetHitZone(FROPHitResult& HitResult, const UROPHurtboxComponent* Hurtbox)
{
    if (nullptr == Hurtbox)
    {
        return;
    }

    int32 HitZoneIndex = INDEX_NONE;
    const FROPHitZone& HitZone = Hurtbox->ResolveHitZone(HitResult.HitBone, &HitZoneIndex);
    HitResult.HitZoneIndex = HitZoneIndex;
    HitResult.HitZoneTag = HitZone.HitZoneTag;
}

void ROPHitTarget::SetHitDirection(FROPHitResult& HitResult, EROPHitDirectionBasis Basis, const FVector& DirectionToAttack, const FVector& AttackOrigin)
{
    FVector Direction = DirectionToAttack;
    HitResult.HitDirectionBasis = Basis;

    // Attacker 기준이거나 방향을 못 구함 (구간 첫 틱 / 중심에 맞음) -> 공격 위치 기준
    if (EROPHitDirectionBasis::Attacker == Basis || Direction.IsNearlyZero(KINDA_SMALL_NUMBER))
    {
        HitResult.HitDirectionBasis = EROPHitDirectionBasis::Attacker;
        Direction = AttackOrigin - HitResult.TargetTransform.GetLocation();
    }

    float AngleDifference = 0.0f;
    HitResult.HitDirection = UROPCommonFunctionLibrary::GetDirectionFromVector(
        HitResult.TargetTransform, Direction, AngleDifference, HitResult.HitDirectionLocal);
}