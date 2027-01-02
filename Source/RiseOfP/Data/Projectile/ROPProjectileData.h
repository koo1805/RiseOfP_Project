#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include "ROPProjectileData.generated.h"

// 전방 선언
class UNiagaraSystem;
class USoundBase;
class UStaticMesh;

// 투사체 판정 시점 (직격/겹침/주기는 그 투사체를 만들 때 추가)
UENUM(BlueprintType)
enum class EROPProjectileHitTiming : uint8
{
    Explode,    // 터지는 순간 1회
    Overlap,    // 닿는 동안 -> 간격마다 다시 맞음 (간격 0이면 대상당 1회)
    Direct,     // 가장 먼저 닿은 한 명만 맞고 바로 터짐
};

// 투사체 위치 기준 판정 도형 (Box / Sphere만 사용)
USTRUCT(BlueprintType)
struct RISEOFP_API FROPProjectileShape
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (InvalidEnumValues = "Capsule"))
    EROPHitCheckShapeType ShapeType = EROPHitCheckShapeType::Box;

    // Box 반 크기
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (EditCondition = "ShapeType == EROPHitCheckShapeType::Box", EditConditionHides))
    FVector BoxHalfExtent = FVector(50.0f, 50.0f, 50.0f);

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (EditCondition = "ShapeType == EROPHitCheckShapeType::Sphere", EditConditionHides, ClampMin = "0"))
    float SphereRadius = 50.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
    FVector OffsetLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
    FRotator OffsetRotation = FRotator::ZeroRotator;

    // 투사체 트랜스폼으로 월드 도형 계산 (스케일은 반영하지 않음)
    FROPHitCheckWorldShape BuildWorldShape(const FTransform& ProjectileTransform) const;
};

// 투사체 판정 하나
USTRUCT(BlueprintType)
struct RISEOFP_API FROPProjectileHitInfo
{
    GENERATED_BODY()

    // DT_SkillHit 행 이름
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (GetOptions = "ROPSkillHitSettings.GetSkillHitRowNameOptions"))
    FName SkillHitRowName;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    EROPProjectileHitTiming Timing = EROPProjectileHitTiming::Explode;

    // 다단 히트 간격 -> 0이면 대상당 1회
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (EditCondition = "Timing == EROPProjectileHitTiming::Overlap", EditConditionHides, ClampMin = "0", Units = "s"))
    float HitInterval = 0.0f;

    // 대상당 최대 횟수 -> 0이면 제한 없음 (간격이 0보다 클 때만)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (EditCondition = "Timing == EROPProjectileHitTiming::Overlap && HitInterval > 0", EditConditionHides, ClampMin = "0"))
    int32 MaxHitCount = 0;

    // 같은 공격자가 쏜 같은 투사체끼리, 이 시간 안에는 같은 대상을 한 번만 맞힘 -> 0이면 투사체마다 따로
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (EditCondition = "Timing != EROPProjectileHitTiming::Explode", EditConditionHides, ClampMin = "0", Units = "s"))
    float SharedHitIgnoreTime = 0.0f;

    // 도형이 여러 개 겹쳐도 대상당 1회
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    TArray<FROPProjectileShape> Shapes;
};

// 투사체 이동
USTRUCT(BlueprintType)
struct RISEOFP_API FROPProjectileMoveInfo
{
    GENERATED_BODY()

    // 속도 : Init -> (MidSpeedTime 동안) Mid -> (FinSpeedTime 동안) Fin
    // 등속이면 FinSpeed만 넣음, FinSpeed가 0이면 움직이지 않음
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0"))
    float InitSpeed = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0"))
    float MidSpeed = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0", Units = "s"))
    float MidSpeedTime = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0"))
    float FinSpeed = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0", Units = "s"))
    float FinSpeedTime = 0.0f;

    // 중력 배율 -> 0보다 크면 출발 속도만 쓰고 포물선으로 떨어짐 (속도 3단계와 추적은 쓰지 않음)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (ClampMin = "0"))
    float GravityScale = 0.0f;

    // 높이를 바꾸지 않고 수평으로만 이동
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Direction")
    uint8 bHorizontalOnly : 1 = false;

    // 출발 방향 : true = 대상 쪽 / false = 투사체 앞 방향
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Direction")
    uint8 bAimAtTarget : 1 = false;

    // 대상 쪽으로 출발할 때 앞 방향에서 좌우로 틀 수 있는 최대 각도
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Direction", meta = (EditCondition = "bAimAtTarget", ClampMin = "0", ClampMax = "180", Units = "deg"))
    float AimYawLimit = 180.0f;

    // 출발 방향에서 위로 더 올리는 각도 (던지는 투사체)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Direction", meta = (ClampMin = "-89", ClampMax = "89", Units = "deg"))
    float LaunchPitch = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase")
    uint8 bChase : 1 = false;

    // 출발 뒤 추적을 시작하는 시간
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (EditCondition = "bChase", ClampMin = "0", Units = "s"))
    float ChaseStartTime = 0.0f;

    // 추적하는 시간 -> 끝나면 직진
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (EditCondition = "bChase", ClampMin = "0", Units = "s"))
    float ChaseDuration = 1.5f;

    // 대상과 이 거리 안이면 추적을 끝내고 직진
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (EditCondition = "bChase", ClampMin = "0", Units = "cm"))
    float ChaseEndDistance = 0.0f;

    // 대상이 진행 방향에서 이 각도 밖이면 추적을 끝내고 직진 (지나친 대상에게 되돌아가지 않게)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (EditCondition = "bChase", ClampMin = "0", ClampMax = "180", Units = "deg"))
    float ChaseAngleLimit = 180.0f;

    // 추적 중 1초에 돌 수 있는 각도
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (EditCondition = "bChase", ClampMin = "0", Units = "deg"))
    float ChaseTurnRate = 360.0f;

    // 추적이 끝난 뒤의 속도 -> 0이면 원래 속도 그대로
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chase", meta = (EditCondition = "bChase", ClampMin = "0"))
    float ChaseEndSpeed = 0.0f;

    // 노리는 소켓 / 본 -> 비어 있거나 대상에 없으면 캐릭터 중심
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Direction")
    FName TargetSocketName;

    // 이만큼 날면 터짐 -> 0이면 제한 없음
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End", meta = (ClampMin = "0", Units = "cm"))
    float MaxDistance = 0.0f;

    // 벽까지 이 거리만큼 남으면 닿은 것으로 봄 (투사체 크기)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "End", meta = (ClampMin = "0", Units = "cm"))
    float WallCheckDistance = 0.0f;

    bool IsMoving() const { return FinSpeed > 0.0f; }
};

// 대상이 공격자의 어느 쪽에 있는지에 따른 수명 (공격자 정면 기준, 한 방향 = 90도)
USTRUCT(BlueprintType)
struct RISEOFP_API FROPProjectileLifeTimeBySide
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0.01", Units = "s"))
    float Front = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0.01", Units = "s"))
    float Left = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0.01", Units = "s"))
    float Right = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0.01", Units = "s"))
    float Back = 1.0f;

    // 대상 쪽 각도 -> 수명 (0 = 정면, 양수 = 오른쪽, -180 ~ 180)
    float Select(double TargetYaw) const
    {
        if (TargetYaw >= -45.0 && TargetYaw < 45.0)
        {
            return Front;
        }
        if (TargetYaw >= -135.0 && TargetYaw < -45.0)
        {
            return Left;
        }
        return (TargetYaw >= 45.0 && TargetYaw < 135.0) ? Right : Back;
    }
};

//  투사체 데이터 (투사체 하나 = 에셋 하나)
UCLASS(BlueprintType)
class RISEOFP_API UROPProjectileData : public UDataAsset
{
    GENERATED_BODY()

public:
    // 생성 위치 소켓 (없으면 메시 위치) -> 회전은 캐릭터 방향, bUseSocketDirection을 켜면 소켓 방향
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    FName SpawnSocketName = TEXT("Root");

    // 소켓의 앞(X축) 방향으로 발사
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    uint8 bUseSocketDirection : 1 = false;

    // 소켓 방향으로 발사할 때 위아래 최대 각도
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (EditCondition = "bUseSocketDirection", ClampMin = "0", ClampMax = "90", Units = "deg"))
    float SocketPitchLimit = 90.0f;

    // 수명 -> 끝나면 터짐
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0.01", Units = "s"))
    float LifeTime = 1.0f;

    // 켜면 LifeTime 대신 생성될 때 대상이 있는 방향의 수명을 사용
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life")
    uint8 bUseLifeTimeBySide : 1 = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (EditCondition = "bUseLifeTimeBySide"))
    FROPProjectileLifeTimeBySide LifeTimeBySide;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Move")
    FROPProjectileMoveInfo MoveInfo;

    // 터질 때 그 자리에 생성할 투사체 (맞은 기록과 대상을 이어받음)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life")
    TObjectPtr<UROPProjectileData> ChildData;

    // 공격자가 죽거나 사라지면 터지지 않고 제거
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life")
    uint8 bRemoveOnAttackerDeath : 1 = false;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    TArray<FROPProjectileHitInfo> HitInfos;

    // 캐릭터를 맞히면 수명이 남아도 바로 터짐 (겹침 판정용)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    uint8 bExplodeOnCharacterHit : 1 = false;

    // 캐릭터가 이 거리 안에 닿으면 데미지 없이 터지기만 함 (수류탄) -> 0이면 사용 안 함
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = "0", Units = "cm"))
    float ExplodeContactRadius = 0.0f;

    // 가드 / 피격 방향을 날아온 쪽이 아니라 공격자 위치로 봄 (공격자 가까이에서 흩뿌리는 투사체용)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    uint8 bUseAttackerDirection : 1 = false;

    // 폭발 중심과 맞은 점 사이가 벽에 막히면 맞지 않음
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    uint8 bCheckOcclusion : 1 = true;

    // 벽 검사를 시작하는 높이 (바닥에서 터지는 투사체가 바닥에 막히지 않게)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (EditCondition = "bCheckOcclusion", Units = "cm"))
    float OcclusionStartHeight = 0.0f;

    // 날아가는 메시 (톱니, 수류탄) -> 있으면 클라이언트에 복제됨
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    TObjectPtr<UStaticMesh> Mesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    FTransform MeshTransform = FTransform::Identity;

    // 1초에 도는 각도
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
    FRotator MeshRotationRate = FRotator::ZeroRotator;

    // 투사체에 붙는 이펙트 -> 있으면 클라이언트에 복제됨 (연출이 몽타주에 있으면 비워 둠)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
    TObjectPtr<UNiagaraSystem> Effect;

    // 판정 중심 기준 이펙트 위치
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
    FVector EffectOffset = FVector::ZeroVector;

    // 이펙트 User 값 (이름은 "User." 없이)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
    TMap<FName, float> EffectFloatParameters;

    // 터질 때 그 자리에 한 번 재생하는 이펙트 (공격자가 죽어서 제거될 때는 재생하지 않음)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
    TObjectPtr<UNiagaraSystem> ExplodeEffect;

    // 터질 때 이펙트 User 값 (이름은 "User." 없이)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
    TMap<FName, float> ExplodeEffectFloatParameters;

    // 투사체에 붙어서 나는 소리 -> 터지거나 제거되면 꺼짐
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TObjectPtr<USoundBase> MoveSound;

    // 터질 때 그 자리에서 한 번 나는 소리 (공격자가 죽어서 제거될 때는 재생하지 않음)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sound")
    TObjectPtr<USoundBase> ExplodeSound;

    // 클라이언트에 보여 주거나 들려줄 것이 있는지 -> 있으면 복제
    bool HasPresentation() const { return Mesh || Effect || ExplodeEffect || MoveSound || ExplodeSound; }
};