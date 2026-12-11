#pragma once

#include <CoreMinimal.h>

// 전방 선언
struct FROPHurtboxWorldShape;

// Hurtbox 접촉 결과 (도형 하나에 대한 접촉/쿼리 정보)
struct FROPHurtboxQueryHit
{
    // 접촉 결과에 넘긴 도형 배열에서의 인덱스
    int32 ShapeIndex = INDEX_NONE;

    // 맞은 도형의 Bone 이름 (히트존 조회 키)
    FName BoneName;

    // Sweep 진행률 (0 = 시작 위치 / 1 = 끝 위치) -> 처음 닿는 순간의 공격 구 위치
    float SweepTime = 0.0f;

    // 맞은 지점 (Hurtbox 표면 위)
    FVector ImpactPoint = FVector::ZeroVector;

    // Hurtbox -> 공격쪽 방향 단위 벡터
    FVector DirectionToAttack = FVector::ZeroVector;

    // 닿은 순간 공격 구의 중심 / Box는 Box위에서 Hurtbox와 가장 가까운 점
    FVector AttackCenter = FVector::ZeroVector;

    // 겹친 깊이 (두 반지름의 합 - 축 사이의 거리) -> Sweep으로 닿았으면 거의 0 / 시작부터 겹쳐있으면 양수
    float PenetrationDepth = 0.0f;
};

/*  Hurtbox 접촉 결과 함수
    Hurtbox 컴포넌트나 서버 리와인드시 기록에서 꺼낸 WorldShape 배열만 받음

    모든 판정은 [ 선분 + 반지름 ] 2개의 거리 계산 하나로 끝남
    - Hurtbox : Sphere = 길이 0인 선분 / Capsule = 선분
    - Attack  : 움직이는 Sphere(Start -> End) = 선분, 정지한 Capsule = 선분, 정지한 Sphere = 길이가 0 인 선분

    접촉 판정 -> 두 선분의 최단 거리 <= 두 반지름의 합

    Sweep은 처음 접촉한 순간을 구함 -> 시작과 가장 가까운 순간 사이를 이분 탐색하면 첫 접촉 시점이 하나로 정해짐
                                 -> 공격 Box는 예외 / 공격 Box는 Box 로컬 공간에서 축과의 최단 거리를 황금 분할로 탐색, Sweep 없음 (서브스텝 겹침 판정)

    ## 일단은 Box 도형은 지원하지 않음 -> 박스는 접촉하지 않은것으로 판정 : 추후 할 수도...
*/
namespace ROPHurtboxQuery
{
    // 움직이는 Sphere가 도형 하나에 접촉하는지 검사 -> 접촉하면 true
    bool SweepSphereToShape(const FVector& Start, const FVector& End, float Radius, const FROPHurtboxWorldShape& Shape, FROPHurtboxQueryHit& OutHit);

    // 움직이는 Sphere가 도형 배열에 접촉하는지 검사 -> 가장 먼저 접촉하는 도형 (같은 시점이면 더 깊이 겹친쪽)
    bool SweepSphereToShapes(const FVector& Start, const FVector& End, float Radius, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit);

    // 정지한 Sphere가 도형 배열에 접촉했는지 검사
    bool OverlapSphereToShapes(const FVector& Center, float Radius, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit);

    // 정지한 Capsule이 도형 하나에 접촉했는지 검사
    bool OverlapCapsuleToShape(const FVector& PointA, const FVector& PointB, float Radius, const FROPHurtboxWorldShape& Shape, FROPHurtboxQueryHit& OutHit);

    // 정지한 Capsule이 도형 배열에 접촉했는지 검사
    bool OverlapCapsuleToShapes(const FVector& PointA, const FVector& PointB, float Radius, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit);

    // 정지한 Box가 도형 하나에 접촉했는지 검사 : HalfExtent = 중심에서 각 면까지 거리
    bool OverlapBoxToShape(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent, const FROPHurtboxWorldShape& Shape, FROPHurtboxQueryHit& OutHit);

    // 정지한 Box가 도형 배열에 접촉했는지 검사 : HalfExtent = 중심에서 각 면까지 거리
    bool OverlapBoxToShapes(const FVector& Center, const FQuat& Rotation, const FVector& HalfExtent, const TArray<FROPHurtboxWorldShape>& Shapes, FROPHurtboxQueryHit& OutHit);
}