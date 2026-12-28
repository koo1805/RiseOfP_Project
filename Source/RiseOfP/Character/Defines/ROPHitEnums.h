#pragma once

#include <CoreMinimal.h>
#include "ROPHitEnums.generated.h"

// 판정 시스템 열거형
UENUM(BlueprintType)
enum class EROPHitDirectionBasis : uint8
{
    // 공격자 위치 -> 맞는 캐릭터
    Attacker,

    // 공격 도형이 움직인 방향
    SwingDirection,

    // 맞는 캐릭터 중심 -> 맞은 지점
    HitPosition,
};

// 피격 모션 열거형
UENUM(BlueprintType)
enum class EROPHitMotionType : uint8
{
    // 피격 모션 없음
    None,

    // 일반 피격
    Hit,

    // 약한 넉백
    KnockbackWeak,

    // 일반 넉백
    Knockback,

    // 강한 넉백
    KnockbackStrong,

    // 끌려가며 다운
    DownDrag,

    // 내려찍혀 다운
    DownStamp,

    // 날아가며 다운
    DownAway,

    // 띄워지며 다운
    DownUp,

    // 버티기
    Endure,

    // 모션 재생 안함
    DisableMotion,

    // 와이어 피격
    WireHit,

    // 와이어로 끌어당김
    WirePulling,

    // 가드 피격 (히트 데이터에는 쓰지 않음, 가드 성공 때 서버가 고름)
    GuardHit UMETA(Hidden),
    GuardHitStrong UMETA(Hidden),
    GuardHitHeavy UMETA(Hidden),

    // 가드 브레이크
    GuardBreak UMETA(Hidden),

    // 튕김 (히트 데이터에는 쓰지 않음, 단단한 부위를 때린 공격자에게 서버가 보냄)
    Repulse UMETA(Hidden),

    // 벽 튕김 (히트 데이터에는 쓰지 않음, 무기가 벽·물체에 닿은 공격자에게 서버가 보냄)
    ObjectRepulse UMETA(Hidden),
};

// 히트가 맞힐 수 있는 대상
UENUM(BlueprintType)
enum class EROPHitHostileType : uint8
{
    // 상대 팀
    Enemy,

    // 모두 (화살/폭발 등, 아군 피해는 아직 없음 -> 상대 팀만)
    All,

    // 모두 + 자기 자신
    AllAndSelf,

    // 처형(페이탈) 대상만
    FatalOnly,

    // 아군 (버프/회복 등)
    Friend,

    // 자기 자신 (Dash_Fall_Col 등 데미지 0인 자기 판정)
    Self,
};

// 막았을 때 가드 피격 종류
UENUM(BlueprintType)
enum class EROPGuardAttackType : uint8
{
    Normal,
    Strong,
    Heavy,
};

// 피격 FX 세기 (원작 ELSwingPowerType, _hit_fx_level)
// 피격 FX 표에서 다섯 단계 중 하나를 고르는 데 쓴다
UENUM(BlueprintType)
enum class EROPHitFxLevel : uint8
{
    VeryLight,
    Light,
    Medium,
    Heavy,
    VeryHeavy,
};

// 튕김 방향 (원작 _repulse_direction), None이면 튕기지 않는 공격
UENUM(BlueprintType)
enum class EROPRepulseDirection : uint8
{
    None,
    Left,
    Right,
};

// 무엇으로 때렸는지 -> 공격자의 능력치(강인도 공격력 등)를 어디서 읽을지 정한다
UENUM(BlueprintType)
enum class EROPHitSource : uint8
{
    Default,    // 평소 공격 : 들고 있는 무기, 없으면 맨손 (몬스터 포함)
    LegionArm   // 리전암
};
