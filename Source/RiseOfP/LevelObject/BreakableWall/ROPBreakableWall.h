// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include <CoreMinimal.h>
#include <LevelObject/ROPLevelObject.h>
#include "ROPBreakableWall.generated.h"

class AROPCharacterBase;
class AROPEnemySpawner;
class UAudioComponent;
class UBoxComponent;
class UMeshComponent;
class UNiagaraComponent;
class UPrimitiveComponent;

/**
 * 플레이어가 다가오면 깨지는 벽 (원작 BP_DestructionSpot + DM_Waterfall_*)
 *
 * 깨질지는 서버가 정하고 깨진 상태만 복제한다. 파편, 이펙트, 소리는 각 클라이언트가 스스로 재생한다.
 * 벽이 깨질 때 LinkedSpawner가 몬스터를 스폰한다 (스포너의 bSpawnOnBeginPlay를 꺼 둔다).
 * 저장하지 않으므로 맵을 다시 불러오면(다음 원정) 멀쩡한 벽으로 돌아간다.
 *
 * 벽 모양은 BP 자식이 컴포넌트로 추가하고, 컴포넌트 태그로 역할을 정한다.
 *  - Intact : 깨지는 순간 사라진다
 *  - Debris : 깨지는 순간 보이면서 튀어 나간다 (단순 콜리전이 있는 메시여야 한다)
 *  - 태그 없음 : 깨진 뒤에도 그대로 남는다
 */
UCLASS()
class RISEOFP_API AROPBreakableWall : public AROPLevelObject
{
    GENERATED_BODY()

public:
    AROPBreakableWall();

#pragma region [Parent Functions Override]
public:
    virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
    virtual void Tick(float DeltaSeconds) override;

protected:
    virtual void BeginPlay() override;
#pragma endregion

#pragma region [Member Functions]
public:
    /* 서버 : 벽을 깬다. 이미 깨졌으면 무시. 나오는 몬스터는 Breaker에게 바로 달려든다 */
    void Break(AROPCharacterBase* Breaker);

    bool IsBroken() const { return bBroken; }

private:
    UFUNCTION()
    void HandleTriggerBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
        UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

    UFUNCTION()
    void OnRep_Broken();

    /* 막던 충돌을 끄고 벽을 없앤다. bPlayEffects면 파편을 날리고 이펙트와 소리를 재생한다 */
    void ApplyBroken(bool bPlayEffects);

    void LaunchDebris();

    /* 깨지는 순간을 본 것으로 칠지 (나중에 들어왔거나 멀리 있다가 온 클라이언트는 깨진 모습만 본다) */
    bool ShouldPlayBreakEffects() const;

    /* 태그가 붙은 메시 (BP 자식이 추가한 컴포넌트) */
    TArray<UMeshComponent*> GetTaggedMeshes(FName Tag) const;
#pragma endregion

#pragma region [Member Variables]
public:
    static const FName IntactTag;
    static const FName DebrisTag;

protected:
    /* 벽이 깨질 때 몬스터를 스폰하는 스포너. 벽과 같은 레벨에 있어야 한다 */
    UPROPERTY(EditInstanceOnly, Category = "BreakableWall")
    TObjectPtr<AROPEnemySpawner> LinkedSpawner;

    /* 파편이 튀는 속도 (벽 안쪽에서 바깥쪽으로, 위로 치우친 몫은 DebrisUpSpeed) */
    UPROPERTY(EditAnywhere, Category = "BreakableWall|Debris", meta = (ClampMin = "0.0", ForceUnits = "cm/s"))
    float DebrisSpeed = 450.f;

    UPROPERTY(EditAnywhere, Category = "BreakableWall|Debris", meta = (ClampMin = "0.0", ForceUnits = "cm/s"))
    float DebrisUpSpeed = 120.f;

    /* 파편이 구르는 속도 */
    UPROPERTY(EditAnywhere, Category = "BreakableWall|Debris", meta = (ClampMin = "0.0", ForceUnits = "deg/s"))
    float DebrisSpinSpeed = 240.f;

    /* 파편이 녹기 시작하는 시간 (원작 DissolveEffectDelayTime 5초)과 다 녹는 데 걸리는 시간 */
    UPROPERTY(EditAnywhere, Category = "BreakableWall|Debris", meta = (ClampMin = "0.0", ForceUnits = "s"))
    float DebrisLifeTime = 5.f;

    UPROPERTY(EditAnywhere, Category = "BreakableWall|Debris", meta = (ClampMin = "0.01", ForceUnits = "s"))
    float DebrisFadeTime = 2.f;

    /* 파편 머티리얼의 디졸브 파라미터 (원작 이름, 1 = 온전함, 0 = 다 사라짐) */
    UPROPERTY(EditDefaultsOnly, Category = "BreakableWall|Debris")
    FName DissolveParameterName = TEXT("CH_Dissolve_Control");

private:
    UPROPERTY(ReplicatedUsing = OnRep_Broken)
    bool bBroken = false;

    /* 깨진 서버 시각. 늦게 본 클라이언트가 연출을 건너뛰는 데 쓴다 */
    UPROPERTY(Replicated)
    float BreakServerTime = 0.f;

    /* 연출을 이미 적용했는지 (복제와 BeginPlay가 겹쳐도 한 번만) */
    bool bBrokenApplied = false;

    /* 날아간 파편과 경과 시간 (Tick은 파편이 있는 동안만 켜진다) */
    float DebrisElapsed = 0.f;
    TArray<TWeakObjectPtr<UMeshComponent>> FlyingDebris;
#pragma endregion

#pragma region [Components]
protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> SceneRoot;

    /* 깨지기 전까지 길을 막는 상자 (벽 메시 자체는 충돌이 없다) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> Blocker;

    /* 플레이어가 들어오면 벽이 깨지는 구역 (원작 AdditionalDestructionVolume) */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UBoxComponent> BreakTrigger;

    /* 파편이 튀어 나가는 중심. 벽 뒤쪽에 두면 파편이 플레이어 쪽으로 튄다 */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<USceneComponent> BurstOrigin;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UNiagaraComponent> BreakEffect;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
    TObjectPtr<UAudioComponent> BreakAudio;
#pragma endregion
};
