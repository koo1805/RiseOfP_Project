#pragma once

#include <CoreMinimal.h>
#include <Engine/DataAsset.h>
#include <Character/Defines/ROPHitCheckTypes.h>
#include "ROPProjectileData.generated.h"

// 투사체 판정 시점 (직격/겹침/주기는 그 투사체를 만들 때 추가)
UENUM(BlueprintType)
enum class EROPProjectileHitTiming : uint8
{
    Explode,    // 터지는 순간 1회
    Overlap,    // 닿는 동안 -> 간격마다 다시 맞음 (간격 0이면 대상당 1회)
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

    // 도형이 여러 개 겹쳐도 대상당 1회
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    TArray<FROPProjectileShape> Shapes;
};

//  투사체 데이터 (투사체 하나 = 에셋 하나)
UCLASS(BlueprintType)
class RISEOFP_API UROPProjectileData : public UDataAsset
{
    GENERATED_BODY()

public:
    // 생성 위치 소켓 (없으면 메시 위치) -> 회전은 소켓이 아니라 캐릭터 방향 사용
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
    FName SpawnSocketName = TEXT("Root");

    // 수명 -> 끝나면 터짐
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Life", meta = (ClampMin = "0.01", Units = "s"))
    float LifeTime = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    TArray<FROPProjectileHitInfo> HitInfos;

    // 캐릭터를 맞히면 수명이 남아도 바로 터짐 (겹침 판정용)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    uint8 bExplodeOnCharacterHit : 1 = false;

    // 폭발 중심과 맞은 점 사이가 벽에 막히면 맞지 않음
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit")
    uint8 bCheckOcclusion : 1 = true;

    // 벽 검사를 시작하는 높이 (바닥에서 터지는 투사체가 바닥에 막히지 않게)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hit", meta = (EditCondition = "bCheckOcclusion", Units = "cm"))
    float OcclusionStartHeight = 0.0f;
};