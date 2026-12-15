#pragma once

#include <CoreMinimal.h>
#include "ROPHitCheckTypes.generated.h"

// 전방 선언
class USkeletalMeshComponent;
class UWorld;

struct FROPHurtboxWorldShape;
struct FROPHurtboxQueryHit;

UENUM(BlueprintType)
enum class EROPHitCheckShapeType : uint8
{
    Box,
    Capsule,
    Sphere,
};

// 무기 판정이 사용할 부착된 위치 열거형
// R = Item.EquipmentSlots.Weapons / L = Item.EquipmentSlots.WeaponSub / EX1, EX2 = 무기 3개 이상 (몬스터쪽) -> 아직 슬롯 없음 : 기본 값 R로 처리
UENUM(BlueprintType)
enum class EROPWeaponAttachPoint : uint8
{
    Right,
    Left,
    EX01,
    EX02,
};

// 공격 판정 도형 (월드 공간, 매 틱 계산하는 실행 중 값)
struct FROPHitCheckWorldShape
{
    EROPHitCheckShapeType ShapeType = EROPHitCheckShapeType::Box;

    // 도형 중심과 회전 (Box 판정, 디버그 그리기에 사용)
    FVector Center = FVector::ZeroVector;
    FQuat Rotation = FQuat::Identity;

    // Sphere = 같은 점 / Capsule = 선분 양 끝 (반구 중심)
    FVector PointA = FVector::ZeroVector;
    FVector PointB = FVector::ZeroVector;

    // Sphere / Capsule 반지름
    float Radius = 0.0f;

    // Box 반 크기
    FVector BoxHalfExtent = FVector::ZeroVector;
};

// 공격 판정 도형 정보 (노티파이에 저장되는 로컬 값)
USTRUCT()
struct FROPHitCheckShapeInfo
{
    GENERATED_BODY()

    // 도형이 붙을 소켓(본) -> 비우면 메시 컴포넌트 위치 기준
    UPROPERTY(EditAnywhere, Category = "Shape")
    FName SocketName;

    UPROPERTY(EditAnywhere, Category = "Shape")
    EROPHitCheckShapeType ShapeType = EROPHitCheckShapeType::Box;

    // Capsule 반지름
    UPROPERTY(EditAnywhere, Category = "Shape", meta = (EditCondition = "ShapeType == EROPHitCheckShapeType::Capsule", EditConditionHides, ClampMin = "0"))
    float CapsuleRadius = 30.0f;

    // Capsule 전체 길이 (양 끝 반구 포함, 축 = 로컬 Z) -> 반지름 x 2보다 짧으면 구가 됨
    UPROPERTY(EditAnywhere, Category = "Shape", meta = (EditCondition = "ShapeType == EROPHitCheckShapeType::Capsule", EditConditionHides, ClampMin = "0"))
    float CapsuleLength = 100.0f;

    // Sphere 반지름
    UPROPERTY(EditAnywhere, Category = "Shape", meta = (EditCondition = "ShapeType == EROPHitCheckShapeType::Sphere", EditConditionHides, ClampMin = "0"))
    float SphereRadius = 50.0f;

    // Box 반 크기 (중심에서 각 면까지 거리)
    UPROPERTY(EditAnywhere, Category = "Shape", meta = (EditCondition = "ShapeType == EROPHitCheckShapeType::Box", EditConditionHides))
    FVector BoxHalfExtent = FVector(50.0f, 50.0f, 50.0f);

    // 소켓 기준 위치/회전 오프셋
    UPROPERTY(EditAnywhere, Category = "Shape")
    FVector OffsetLocation = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, Category = "Shape")
    FRotator OffsetRotation = FRotator::ZeroRotator;

    // true : 이전 틱 위치 -> 지금 위치 Sweep (Sphere / Capsule) / false : 매 틱 겹침 판정 (원작 기본)
    // Box는 Sweep하지 않음 (항상 겹침 판정)
    UPROPERTY(EditAnywhere, Category = "Check")
    uint8 bUseSweepTest : 1 = false;

    // 다단 히트 간격(초) -> 0이면 구간당 대상 1회
    UPROPERTY(EditAnywhere, Category = "Check", meta = (ClampMin = "0"))
    float TickInterval = 0.0f;

    // 다단 히트 최대 횟수 -> 0이면 제한 없음 (TickInterval > 0일 때만 의미 있음)
    UPROPERTY(EditAnywhere, Category = "Check", meta = (ClampMin = "0", EditCondition = "TickInterval > 0"))
    int32 TickIntervalMaxCount = 0;

    // 소켓 위치 + 오프셋으로 월드 도형 계산 -> 소켓이 없으면 false
    bool BuildWorldShape(const USkeletalMeshComponent* MeshComp, FROPHitCheckWorldShape& OutShape) const;
};

namespace ROPHitCheck
{
    /*  공격 도형 하나를 Hurtbox 도형 배열과 판정
        - PrevShape가 있고 같은 종류면 Sweep (Sphere = 구 Sweep / Capsule = 축 위 점들을 구 Sweep)
        - PrevShape가 nullptr이거나 Box면 겹침 판정
    */
    bool QueryHurtbox(const FROPHitCheckWorldShape& Shape, const FROPHitCheckWorldShape* PrevShape, const TArray<FROPHurtboxWorldShape>& HurtboxShapes, FROPHurtboxQueryHit& OutHit);

    // 디버그 그리기 (ENABLE_DRAW_DEBUG일 때만)
    void DrawShape(const UWorld* World, const FROPHitCheckWorldShape& Shape, const FColor& Color, float Duration);
}