// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AI/Defines/ROPAIEnums.h"
#include "Engine/TargetPoint.h"
#include "GameFramework/Actor.h"
#include "ROPEnemySpawner.generated.h"

class AROPMonsterBase;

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
    void SpawnEnemies();
    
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
    
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    float SpawnRangeRadius = 500.0f;
    
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    int32 MaxSpawnTryCount = 5;
    
    UPROPERTY(EditAnywhere, Category="SpawnerSetting")
    float MaxFloorHeightDiff = 200.0f;
};
