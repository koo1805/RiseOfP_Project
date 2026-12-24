#pragma once

#include <CoreMinimal.h>
#include <GenericTeamAgentInterface.h>
#include <Character/Defines/ROPHitEnums.h>

// 전방 선언
class AActor;
class UROPHurtboxComponent;
class UWorld;

struct FHitResult;
struct FROPHitResult;
struct FROPSkillHitRow;

// 근접 / 투사체 공용 대상 검사 (서버)
namespace ROPHitTarget
{
    // 상대 팀을 맞힐 수 있는 히트인지 (히트 데이터 HostileType) -> 행이 없으면 맞힘
    RISEOFP_API bool CanHitOpponent(const FROPSkillHitRow* SkillHitRow);

    // 때릴 수 있는 대상이면 Hurtbox 반환, 아니면 nullptr
    // 제외 : 공격자 자신, 같은 팀, ASC 없음(NPC), 사망, 기절(bIgnoreDowned), Hurtbox가 없거나 꺼짐
    // 팀을 따로 받음 -> 투사체는 공격자가 사라진 뒤에도 발사 때의 팀으로 검사
    RISEOFP_API UROPHurtboxComponent* GetHittableHurtbox(const AActor* Attacker, FGenericTeamId AttackerTeam, const AActor* Target, bool bIgnoreDowned);

    // 대상이 무적이라 이 Hit를 버려야 하는지
    RISEOFP_API bool IsTargetInvulnerable(const AActor* Target, const FROPSkillHitRow* SkillHitRow, const TCHAR*& OutReason);

    // Start와 맞은 점 사이가 지형/벽/소품에 막혔는지 (근접 = 공격자 중심, 폭발 = 폭발 중심)
    RISEOFP_API bool IsBlockedByWall(const UWorld* World, const FVector& Start, const FVector& HitPoint, const AActor* Attacker, const AActor* Target, FHitResult& OutBlockHit);

    // 맞은 Bone으로 부위 인덱스/태그를 채움
    RISEOFP_API void SetHitZone(FROPHitResult& HitResult, const UROPHurtboxComponent* Hurtbox);

    // 피격 방향을 채움 (Target, TargetTransform을 먼저 채워야 함)
    // DirectionToAttack : 맞는 캐릭터 -> 공격이 들어온 쪽
    // AttackOrigin      : Attacker 기준이거나 방향을 못 구했을 때 쓰는 공격 위치
    RISEOFP_API void SetHitDirection(FROPHitResult& HitResult, EROPHitDirectionBasis Basis, const FVector& DirectionToAttack, const FVector& AttackOrigin);
}