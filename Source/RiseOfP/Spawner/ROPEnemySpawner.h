// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AI/Defines/ROPAIEnums.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Item/Defines/ROPItemStructs.h"
#include "ROPEnemySpawner.generated.h"

class AROPCharacterBase;
class AROPMonsterBase;
class AROPEnemySpawner;

/* 스폰한 몬스터가 모두 죽었다 (서버) */
DECLARE_MULTICAST_DELEGATE_OneParam(FROPOnAllEnemiesDead, AROPEnemySpawner* /* Spawner */);

USTRUCT()
struct FROPEnemySpawnEntry
{
    GENERATED_BODY()
    
    UPROPERTY(EditAnywhere)
    TSubclassOf<AROPMonsterBase> MonsterClass;
    
    UPROPERTY(EditAnywhere)
    bool bRandomInitialBehavior = true;
    
    UPROPERTY(EditAnywhere, meta=(EditCondition="!bRandomInitialBehavior", EditConditionHides))
    EROPMonsterInitialBehavior InitialBehavior = EROPMonsterInitialBehavior::None;
    
    UPROPERTY(EditAnywhere)
    bool bRandomPosition = true;
    
    // EditConditionsHides -> meta의 editcondition조건이 만족되지 않으면 에디터에서 프로퍼티를 숨김
    UPROPERTY(EditAnywhere, meta=(ClampMin = "1",  EditCondition="bRandomPosition", EditConditionHides))
    int32 SpawnCount = 1;
    
    UPROPERTY(EditAnywhere, meta=(EditCondition="!bRandomPosition", EditConditionHides))
    bool bUseTargetPoint = false;
    
    UPROPERTY(EditAnywhere, meta=(MakeEditWidget, EditCondition="!bRandomPosition && !bUseTargetPoint", EditConditionHides))
    FTransform SpawnPoint;
    
    UPROPERTY(EditAnywhere, meta=(EditCondition="!bRandomPosition && bUseTargetPoint", EditConditionHides))
    TObjectPtr<ATargetPoint> TargetPoint = nullptr;
};

/*
 * 몬스터 스포너 클래스
 */
UCLASS()
class RISEOFP_API AROPEnemySpawner : public AActor
{
    GENERATED_BODY()

public:
    // Sets default values for this actor's properties
    AROPEnemySpawner();

protected:
    // Called when the game starts or when spawned
    virtual void BeginPlay() override;
    
public:
    /* 서버 : 목록의 몬스터를 모두 스폰한다. InitialTarget이 있으면 감지를 기다리지 않고 바로 그 대상에게 달려든다 */
    void SpawnEnemies(AROPCharacterBase* InitialTarget = nullptr);
    
private:
    AROPMonsterBase* SpawnEnemy(TSubclassOf<AROPMonsterBase> MonsterClass,
        const FTransform& SpawnTransform, ESpawnActorCollisionHandlingMethod CollisionHandlingMethod,
         EROPMonsterInitialBehavior InitialBehavior);
    
    AROPMonsterBase* SpawnAtRandomLocation(TSubclassOf<AROPMonsterBase> MonsterClass, EROPMonsterInitialBehavior InitialBehavior);
    
    // 랜덤한 스폰 위치를 반환하는 함수
    bool FindSpawnLocation(TSubclassOf<AROPMonsterBase> MonsterClass, FVector& OutLocation);
    
    // 스폰 위치의 유효성 검사 함수
    bool IsRandomLocationValidate(TSubclassOf<AROPMonsterBase> MonsterClass, const FNavLocation& TargetLocation, FVector& OutLocation);

private:
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    TArray<FROPEnemySpawnEntry> SpawnEnemyEntries;
    
    /* 게임이 시작될 때 바로 스폰할지. 끄면 밖에서 SpawnEnemies를 부를 때 스폰한다 (깨지는 벽 등) */
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    bool bSpawnOnBeginPlay = true;
    
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    float SpawnRangeRadius = 500.0f;
    
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    int32 MaxSpawnTryCount = 5;
    
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    float MaxFloorHeightDiff = 200.0f;

#pragma region [Clear Reward]
    /*
     * 전멸 보상 (서버)
     *  - 실제로 스폰된 몬스터만 기억한다. 스폰에 실패한 수는 세지 않으며, 한 마리도 스폰되지 않으면 이벤트도 없다
     *  - 사망(State.Dead)하거나 사망 없이 제거되면(맵 밖으로 떨어짐) 목록에서 빼고, 비면 OnAllEnemiesDead를 낸다
     *  - 스포너는 보상 내용만 들고 있고, 지급은 이벤트를 받은 GameMode(AROPGMInGame)가 한다
     */
public:
    const TArray<FROPDropItem>& GetClearRewards() const { return ClearRewards; }

    FROPOnAllEnemiesDead OnAllEnemiesDead;

private:
    /* 스폰한 몬스터의 사망과 제거를 구독한다 */
    void WatchEnemy(AROPMonsterBase* Monster);

    void HandleEnemyDeadTagChanged(const FGameplayTag Tag, int32 NewCount, TWeakObjectPtr<AROPMonsterBase> Monster);

    UFUNCTION()
    void HandleEnemyDestroyed(AActor* DestroyedActor);

    /* 살아 있는 목록에서 뺀다. 마지막 한 마리였으면 전멸을 알린다 */
    void RemoveAliveEnemy(const AActor* Enemy);

private:
    /* 스폰한 몬스터를 모두 잡으면 접속한 플레이어 전원에게 각각 충전해 주는 소모품 (비우면 보상 없음)
       획득 알림 대신 충전 연출이 나오므로 퀵슬롯에서 수량이 보이는 기본 소모품(펄스전지)만 넣는다. 그 밖의 아이템은 드랍 표로 준다 */
    UPROPERTY(EditAnywhere, Category="SpawnerSetting|Clear Reward")
    TArray<FROPDropItem> ClearRewards;

    TArray<TWeakObjectPtr<AROPMonsterBase>> AliveEnemies;
#pragma endregion
};
