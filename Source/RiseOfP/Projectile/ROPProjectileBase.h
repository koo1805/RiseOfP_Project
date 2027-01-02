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
class UROPProjectileMovementComponent;
class UNiagaraComponent;
class UAudioComponent;
class UStaticMeshComponent;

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

    // 노리는 대상 (추적, 출발 방향) -> 없으면 가장 가까운 상대
    AActor* Target = nullptr;

    // 대상이 없을 때 가장 가까운 상대를 노릴지 -> 끄면 앞으로 날아감 (투척 아이템)
    uint8 bFindNearestTarget : 1 = true;

    // 공격력 / 강인도 공격력 -> 비워 두면 공격자와 무기 값 (투척 아이템만 넣음)
    TOptional<FROPHitAttackPower> AttackPower;
    TOptional<float> ToughPower;
};

/*  투사체 (서버에서 생성하고 판정)
    - 공격력, 팀, 데미지 스펙은 발사 순간의 값을 보관 -> 공격자가 죽거나 사라져도 그대로 판정
    - 대상 검사는 ROPHitTarget, 데미지 계산은 ROPHitDamage (근접과 공용)
    - 맞은 뒤 : 플레이어는 방어 유예, 몬스터는 바로 적용 + 피격 리액션

    - 이펙트나 소리가 있는 투사체만 클라이언트에 복제 -> 클라이언트는 이동과 연출만, 판정은 서버만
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
    // 서버 : 겹침 판정, 이동, 공격자 사망 검사가 있는 투사체만 틱
    virtual void Tick(float DeltaTime) override;

    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

    // 클라이언트 : 서버 위치 / 속도를 받음
    virtual void PostNetReceiveLocationAndRotation() override;
    virtual void PostNetReceiveVelocity(const FVector& NewVelocity) override;

private:
    // 발사 순간의 값 보관
    void InitProjectile(const FROPProjectileLaunchParams& Params);

    // 서버 : 수명, 틱, 이동 시작
    void BeginServer();

    // 서버 : 이 투사체의 수명 -> 방향별 수명을 쓰면 공격자 기준 대상 방향으로 고름
    float ResolveLifeTime() const;

    // 이펙트 (데디케이티드 서버에는 없음)
    void CreateEffect();
    void RemoveEffect();
    void DestroyEffect();

    // 날아가는 메시 (데디케이티드 서버에는 없음)
    void CreateMesh();
    void HideMesh();

    // 터질 때 이펙트와 소리 (데디케이티드 서버에는 없음)
    void PlayExplodeEffect() const;

    // 날아가는 동안 소리 (데디케이티드 서버에는 없음)
    void PlayMoveSound();
    void StopMoveSound();

    UFUNCTION()
    void OnRep_Exploded();

    // 터짐 : 폭발 판정 -> 사라짐
    void Explode(const TCHAR* Reason);

    // 겹침 판정 : 지난 틱 위치 -> 지금 위치
    void CheckOverlap();

    // 캐릭터에 닿았는지 (ExplodeContactRadius) -> 닿은 순간의 투사체 위치
    bool FindContact(FVector& OutLocation) const;

    // 판정 하나를 처리 -> 맞은 대상이 있으면 true (FromTransform : 겹침 판정의 시작 위치)
    bool ApplyHitInfo(const FROPProjectileHitInfo& HitInfo, const FTransform& FromTransform);

    // 겹침 판정으로 지금 (다시) 맞을 수 있는 대상인지
    bool CanOverlapHit(const FROPProjectileHitInfo& HitInfo, AActor* Target, double Now) const;

    // 같은 공격자의 같은 투사체가 방금 맞힌 대상인지 (SharedHitIgnoreTime)
    bool IsSharedHitIgnored(const FROPProjectileHitInfo& HitInfo, AActor* Target, double Now) const;

    // 데미지 스펙 -> 데미지 0이면 빈 핸들 (맞음 처리는 계속)
    FGameplayEffectSpecHandle MakeDamageSpec(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const;

    // 맞은 대상에게 전달
    void DeliverHit(const FROPHitResult& HitResult, const FROPSkillHitRow* SkillHitRow) const;

    // 수명 끝
    void OnLifeTimeEnd();

    // 투사체 제거 함수
    void RemoveProjectile(const TCHAR* Reason);

    // 판정과 이동을 멈추고 곧 사라지게 함 -> 이미 끝났으면 false
    bool FinishProjectile(const TCHAR* Reason);

    // 다른 객체 스폰 함수
    void SpawnChild();

    // 이동 끝 검사 : 벽 / 최대 거리
    void CheckMoveEnd();

    // 노릴 대상 -> 발사 때 대상이 쓰러졌으면 가장 가까운 상대
    AActor* FindMoveTarget() const;

private:
    UPROPERTY(Transient, Replicated)
    TObjectPtr<const UROPProjectileData> ProjectileData;

    // 자식 투사체에 넘길 값
    UPROPERTY(Transient)
    TSubclassOf<UGameplayEffect> DamageEffectClass;
    TWeakObjectPtr<AActor> TargetActor;

    UPROPERTY(VisibleAnywhere, Category = "Projectile")
    TObjectPtr<UROPProjectileMovementComponent> MovementComponent;

    // 지금까지 날아간 거리
    float MovedDistance = 0.0f;

    TWeakObjectPtr<AActor> Attacker;
    FGenericTeamId AttackerTeam;
    FROPHitAttackPower AttackPower;
    TOptional<float> ToughPower;
    uint8 bFindNearestTarget : 1 = true;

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

    // 끝났는지 -> 클라이언트는 이걸 받고 이펙트를 지움
    UPROPERTY(Transient, ReplicatedUsing = OnRep_Exploded)
    uint8 bExploded : 1 = false;

    // 제거가 아니라 실제로 터져서 끝났는지 -> bExploded와 함께 전달
    UPROPERTY(Transient, Replicated)
    uint8 bPlayExplodeEffect : 1 = false;

    // 이펙트와 메시가 붙는 곳 -> 클라이언트에서 서버 위치로 부드럽게 따라감
    UPROPERTY(VisibleAnywhere, Category = "Projectile")
    TObjectPtr<USceneComponent> VisualRoot;

    UPROPERTY(Transient)
    TObjectPtr<UStaticMeshComponent> MeshComponent;

    UPROPERTY(Transient)
    TObjectPtr<UNiagaraComponent> EffectComponent;

    UPROPERTY(Transient)
    TObjectPtr<UAudioComponent> MoveSoundComponent;

    FTimerHandle EffectTimerHandle;
};
