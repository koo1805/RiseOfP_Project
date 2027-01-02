#pragma once

#include <CoreMinimal.h>
#include <GameplayTagContainer.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include <Character/Defines/ROPHitEnums.h>
#include "ROPHitResult.generated.h"

// 전방 선언
struct FROPHurtboxQueryHit;
struct FGameplayCueParameters;

/*  Hit Task가 공격 판정에 성공하면 이 구조체를 하나 만듬
    피격 방향/데미지/리액션/검증 로그는 이 구조체만 봄

    데이터 채우는 순서
    1. 판정 함수 결과(FROPHurtboxQueryHit) -> SetFromQueryHit() : 맞은 Bone/위치/방향/Sweep 진행률
    2. 노티파이 데이터 (노티파이에 저장한 값) : Hit 데이터 행 이름 / HitIndex / 그룹 / 우선순위
    3. 대상의 Hurtbox ( ResolveHitZone() ) : 부위 인덱스 / 부위 태그
    4. 피격 방향 계산

    서버에서만 만들고 사용 -> 클라이언트는 필요한 값만 이벤트 데이터나 Gameplay Cue로 보냄     */

USTRUCT(BlueprintType)
struct FROPHitResult
{
    GENERATED_BODY()

public:
    // 판정 함수 결과로 데이터를 설정하는 함수 : 맞은 Bone/위치/방향/Sweep 진행률
    void SetFromQueryHit(const FROPHurtboxQueryHit& QueryHit);

    // 대상 액터가 아직 유효한지 (사망 여부 확인 X)
    bool IsValid() const { return Target.IsValid(); }

    // 공격이 날아온 위치 (투사체 = 투사체 위치 / 근접 = 공격자 위치) -> 알 수 없으면 false
    bool GetAttackOrigin(FVector& OutOrigin) const;

    // 피격 Cue의 공통 값 (위치 / 방향 / 공격자)
    void SetCueParameters(FGameplayCueParameters& OutParameters) const;

#pragma region[Actor]
    // 맞은 액터
    UPROPERTY()
    TWeakObjectPtr<AActor> Target;

    // 때린 액터 -> 공격자 위치 기준 피격 방향에 사용
    UPROPERTY()
    TWeakObjectPtr<AActor> Attacker;

    // 무엇으로 때렸는지 (Attacker는 언제나 캐릭터라서 무기인지 리전암인지 구분되지 않는다)
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    EROPHitSource HitSource = EROPHitSource::Default;

    // 몬스터가 쏜 투사체인지 -> 공격자가 사라진 뒤에도 강인도 계산에 사용
    bool bMonsterProjectile = false;

    // 투사체가 따로 가진 강인도 공격력 (투척 아이템) -> 비어 있으면 들고 있는 무기 값
    TOptional<float> ProjectileToughPower;

    // 투사체 위치 (근접은 비워 둠)
    TOptional<FVector> ProjectileOrigin;
#pragma endregion

#pragma region[Hit Info]
    // 맞은 Bone
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    FName HitBone;

    // 히트존 부위 인덱스 (부위 파괴 상태 키)
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    int32 HitZoneIndex = INDEX_NONE;

    // 히트존 부위 태그 -> 히트존 데이터가 없거나 태그를 안넣었으면 비워둠
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    FGameplayTag HitZoneTag;

    // 맞은 지점
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    FVector ImpactPoint = FVector::ZeroVector;

    // Hurtbox -> 공격 쪽 방향 벡터
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    FVector DirectionToAttack = FVector::ZeroVector;

    // 닿은 순간 공격 도형의 중심 -> 이펙트 위치 / 휘두르기 방향 계산에 사용
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    FVector AttackCenter = FVector::ZeroVector;

    // 판정에 사용한 목표 Transform -> 리와인드 시 되감은 값
    UPROPERTY(BlueprintReadOnly, Category = "Hit")
    FTransform TargetTransform;
#pragma endregion

#pragma region[Hit Data Info]
    // Hit 데이터테이블 행 이름
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Data")
    FName SkillHitRowName;

    // 노티파이의 Hit 번호
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Data")
    int32 HitIndex = 0;

    // Hit 그룹 -> 같은 그룹의 도형은 한번 만 피격 -> 피격 중복 체크
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Data")
    int32 HitGroup = 0;

    // 그룹 내의 우선 순위 -> 같은 대상에 여러 도형이 피격 당하면 우선 순위로 판정해 데이터 설정
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Data")
    int32 HitPriority = 0;

    // 판정 구간 번호 (노티파이 구간이 열릴 때마다 새로운 값)
    // 중복 판정 키 = (구간 번호, 그룹, 목표)
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Data")
    int32 HitWindowId = INDEX_NONE;
#pragma endregion

#pragma region[Hit Time Info]
    // Sweep 진행률
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Time")
    float SweepTime = 0.0f;

    // 판정 기준 서버 시간 (리와인드시 되감은 시간)
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Time")
    double HitServerTime = 0.0;
#pragma endregion

#pragma region[Hit Direction Info]
    // 피격 방향 [앞 / 뒤 / 좌 / 우]
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Direction")
    ELOPDirection HitDirection = ELOPDirection::Front;

    // 맞는 캐릭터 기준 2D 방향 (X = 앞쪽 / Y = 오른쪽) -> PlayHitAdditive에 그대로 넘김
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Direction")
    FVector2D HitDirectionLocal = FVector2D::ZeroVector;

    // 피격 방향 계산에 실제로 사용한 기준 (Hit 데이터의 기준을 사용하지 못하면 Attacker기준으로 선택)
    UPROPERTY(BlueprintReadOnly, Category = "Hit|Direction")
    EROPHitDirectionBasis HitDirectionBasis = EROPHitDirectionBasis::Attacker;
#pragma endregion
};