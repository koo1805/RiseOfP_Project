// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <GameFramework/Actor.h>
#include <GameplayEffectTypes.h>
#include <GenericTeamAgentInterface.h>
#include <Templates/SubclassOf.h>
#include <AbilitySystem/ROPHitDamage.h>
#include "ROPProjectileBase.generated.h"

// 전방 선언
class UGameplayEffect;
class UROPProjectileData;

struct FROPHitResult;
struct FROPProjectileHitInfo;
struct FROPSkillHitRow;

// 발사할 때 넘기는 값
struct FROPProjectileLaunchParams
{
    const UROPProjectileData* Data = nullptr;
    AActor* Attacker = nullptr;
    TSubclassOf<UGameplayEffect> DamageEffectClass;
    FTransform SpawnTransform = FTransform::Identity;
};

/*  투사체 (서버에서 생성하고 판정)
    - 공격력, 팀, 데미지 스펙은 발사 순간의 값을 보관 -> 공격자가 죽거나 사라져도 그대로 판정
    - 대상 검사는 ROPHitTarget, 데미지 계산은 ROPHitDamage (근접과 공용)
    - 맞은 뒤 : 플레이어는 방어 유예, 몬스터는 바로 적용 + 피격 리액션

    ##아직 없는 것 : 이동, 복제 (움직이지 않는 투사체는 연출이 몽타주에 있어 서버에만 있으면 됨)
*/
UCLASS(NotBlueprintable)
class RISEOFP_API AROPProjectileBase : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	AROPProjectileBase();

    // 투사체 생성 (서버) -> 데이터나 공격자가 없으면 nullptr
    static AROPProjectileBase* SpawnProjectile(const FROPProjectileLaunchParams& Params);

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:
    // 겹침 판정이 있는 투사체만 틱
    virtual void Tick(float DeltaTime) override;

private:
    // 발사 순간의 값 보관
    void InitProjectile(const FROPProjectileLaunchParams& Params);

    // 터짐 : 폭발 판정 -> 사라짐
    void Explode();

    // 겹침 판정 : 지난 틱 위치 -> 지금 위치
    void CheckOverlap();

    // 판정 하나를 처리 -> 맞은 대상이 있으면 true (FromTransform : 겹침 판정의 시작 위치)
    bool ApplyHitInfo(const FROPProjectileHitInfo& HitInfo, const FTransform& FromTransform);

    // 겹침 판정으로 지금 (다시) 맞을 수 있는 대상인지
    bool CanOverlapHit(const FROPProjectileHitInfo& HitInfo, AActor* Target, double Now) const;

    // 데미지 스펙 -> 데미지 0이면 빈 핸들 (맞음 처리는 계속)
    FGameplayEffectSpecHandle MakeDamageSpec(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const;

    // 맞은 대상에게 전달
    void DeliverHit(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const;

private:
    UPROPERTY(Transient)
    TObjectPtr<const UROPProjectileData> ProjectileData;

    TWeakObjectPtr<AActor> Attacker;
    FGenericTeamId AttackerTeam;
    FROPHitAttackPower AttackPower;

    // 발사 때 만든 스펙 -> 맞을 때마다 복사해서 데미지를 넣음
    FGameplayEffectSpecHandle DamageSpecTemplate;

    FTimerHandle LifeTimerHandle;

    // 겹침 판정 기록 (대상별)
    struct FOverlapHitRecord
    {
        double LastHitTime = 0.0;
        int32 HitCount = 0;
    };
    TMap<TWeakObjectPtr<AActor>, FOverlapHitRecord> OverlapHitRecords;

    // 지난 틱 위치
    FTransform PrevTransform = FTransform::Identity;

    uint8 bMonsterAttacker : 1 = false;
    uint8 bExploded : 1 = false;
};
