// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPEnemySpawner.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "NavigationSystem.h"
#include "Character/Monster/ROPMonsterBase.h"
#include "Character/Monster/AIController/ROPAIController.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GlobalDefines/ROPGameplayTags.h"
#include "GlobalDefines/ROPLogDefines.h"

/* Initial Behavior를 랜덤 혹은 선택해서 반환하는 유틸 함수 */
namespace
{
    EROPMonsterInitialBehavior ResolveInitialBehavior(const FROPEnemySpawnEntry& Entry)
    {
        if (!Entry.bRandomInitialBehavior)
        {
            return Entry.InitialBehavior;
        }

        const UEnum* Enum = StaticEnum<EROPMonsterInitialBehavior>();
        TArray<EROPMonsterInitialBehavior> Candidates;

        // 마지막 항목은 UHT가 자동으로 추가하는 _MAX이므로 제외
        for (int32 ix = 0; ix < Enum->NumEnums() - 1; ++ix)
        {
            const auto Behavior = static_cast<EROPMonsterInitialBehavior>(Enum->GetValueByIndex(ix));
            if (Behavior != EROPMonsterInitialBehavior::None)
            {
                Candidates.Add(Behavior);
            }
        }

        return Candidates.IsEmpty()
            ? EROPMonsterInitialBehavior::None
            : Candidates[FMath::RandHelper(Candidates.Num())];
    }
}

// Sets default values
AROPEnemySpawner::AROPEnemySpawner()
{
    // Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
    PrimaryActorTick.bCanEverTick = false;
}

// Called when the game starts or when spawned
void AROPEnemySpawner::BeginPlay()
{
    Super::BeginPlay();
    
    // 클라이언트면 스폰을 직접 하지 않음 -> 서버만 실행
    if (bSpawnOnBeginPlay && GetNetMode() != NM_Client)
    {
        SpawnEnemies();
    }
    
}

void AROPEnemySpawner::SpawnEnemies(AROPCharacterBase* InitialTarget)
{
    // 배열이 비어있으면 소환 안함
    if (SpawnEnemyEntries.Num() == 0)
    {
        return;
    }
    
    for (auto& Entry : SpawnEnemyEntries)
    {
        if (!Entry.MonsterClass)
        {
            continue;
        }
        
        if (Entry.bRandomPosition)
        {
            // 지정 수량만큼 반복해서 랜덤 위치에 몬스터를 스폰한다.
            for (int ix = 0; ix < Entry.SpawnCount; ++ix)
            {
                // 랜덤 위치 스폰(내부적으로 스폰 가능 여부 검사)
                if (!SpawnAtRandomLocation(Entry.MonsterClass, ResolveInitialBehavior(Entry)))
                {
                    // 스폰 실패 로그 출력
                    UE_LOG(LogTemp, Warning, TEXT("%s: %s 스폰 실패"),
                        *GetName(), *GetNameSafe(Entry.MonsterClass.Get()));
                }
            }
        }
        else
        {
            // 지정 위치에 몬스터 스폰
            FTransform SpawnTransform;
            if (Entry.bUseTargetPoint)
            {
                if (Entry.TargetPoint)
                {
                    SpawnTransform = Entry.TargetPoint->GetActorTransform();
                }
                else
                {
                    // 스폰 실패 로그 출력
                    UE_LOG(LogTemp, Warning, TEXT("%s: %s 스폰 실패, TargetPoint is null"),
                        *GetName(), *GetNameSafe(Entry.MonsterClass.Get()));
                    continue;
                }
            }
            else
            {
                // 스폰 위치가 이상할 경우 아래 주석문을 대신 사용해볼 것
                /* SpawnTransform = Entry.SpawnPoint * GetActorTransform();
                 *SpawnTransform.SetScale3D(Entry.SpawnPoint.GetScale3D()); 
                 */
                SpawnTransform = Entry.SpawnPoint;
            }
            if (!SpawnEnemy(Entry.MonsterClass, SpawnTransform,
                ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn,
                ResolveInitialBehavior(Entry)))
            {
                UE_LOG(LogTemp, Warning, TEXT("%s: %s 스폰 실패"),
                    *GetName(), *GetNameSafe(Entry.MonsterClass.Get()));
            }
        }
    }

    if (InitialTarget)
    {
        for (const TWeakObjectPtr<AROPMonsterBase>& Enemy : AliveEnemies)
        {
            if (AROPAIController* AIController = Enemy.IsValid() ? Enemy->GetController<AROPAIController>() : nullptr)
            {
                AIController->AlertTo(InitialTarget);
            }
        }
    }
}

AROPMonsterBase* AROPEnemySpawner::SpawnEnemy(TSubclassOf<AROPMonsterBase> MonsterClass,
    const FTransform& SpawnTransform, ESpawnActorCollisionHandlingMethod CollisionHandlingMethod,
    EROPMonsterInitialBehavior InitialBehavior)
{
    AROPMonsterBase* Monster = GetWorld()->SpawnActorDeferred<AROPMonsterBase>(
        MonsterClass, SpawnTransform, nullptr, nullptr, CollisionHandlingMethod);
    if (!Monster)
    {
        return nullptr;
    }

    // FinishSpawning 안에서 빙의와 BT 시작이 일어나므로 그 전에 설정
    Monster->SetInitialBehavior(InitialBehavior);
    UE_LOG(LogTemp, Log, TEXT("%s: %s 초기 행동 = %s"),
        *GetName(), *GetNameSafe(Monster), *UEnum::GetValueAsString(Monster->GetInitialBehavior()));

    Monster->FinishSpawning(SpawnTransform);

    // 충돌 때문에 스폰 마무리 중 제거될 수 있음
    if (!IsValid(Monster))
    {
        return nullptr;
    }

    WatchEnemy(Monster);
    return Monster;
}

#pragma region [Clear Reward]
void AROPEnemySpawner::WatchEnemy(AROPMonsterBase* Monster)
{
    AliveEnemies.Add(Monster);

    Monster->OnDestroyed.AddDynamic(this, &ThisClass::HandleEnemyDestroyed);

    if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Monster))
    {
        ASC->RegisterGameplayTagEvent(ROPGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved)
            .AddUObject(this, &ThisClass::HandleEnemyDeadTagChanged, TWeakObjectPtr<AROPMonsterBase>(Monster));
    }
}

void AROPEnemySpawner::HandleEnemyDeadTagChanged(const FGameplayTag Tag, int32 NewCount, TWeakObjectPtr<AROPMonsterBase> Monster)
{
    if (NewCount > 0)
    {
        RemoveAliveEnemy(Monster.Get());
    }
}

void AROPEnemySpawner::HandleEnemyDestroyed(AActor* DestroyedActor)
{
    RemoveAliveEnemy(DestroyedActor);
}

void AROPEnemySpawner::RemoveAliveEnemy(const AActor* Enemy)
{
    /* 이미 뺀 몬스터면 무시한다 (사망한 뒤 시체가 제거될 때) */
    const int32 NumRemoved = AliveEnemies.RemoveAll([Enemy](const TWeakObjectPtr<AROPMonsterBase>& Alive)
    {
        return Alive.Get(true) == Enemy;
    });

    if (!Enemy || NumRemoved == 0 || !AliveEnemies.IsEmpty())
    {
        return;
    }

    ROP_LOG(LogROPGame, Log, TEXT("All enemies dead : Spawner[%s] Rewards[%d]"), *GetName(), ClearRewards.Num());
    OnAllEnemiesDead.Broadcast(this);
}
#pragma endregion

AROPMonsterBase* AROPEnemySpawner::SpawnAtRandomLocation(TSubclassOf<AROPMonsterBase> MonsterClass, EROPMonsterInitialBehavior InitialBehavior)
{
    // 지정 회수만큼 랜덤 위치에 소환을 시도하고, 성공 시 스폰
    for (int ix = 0; ix < MaxSpawnTryCount; ++ix)
    {
        FVector Location;
        if (!FindSpawnLocation(MonsterClass, Location))
        {
            UE_LOG(LogTemp, Warning, TEXT("스폰 위치 찾기 실패!"));
            return nullptr;
        }
    
        UE_LOG(LogTemp, Log, TEXT("Location: %f, %f, %f"), Location.X, Location.Y, Location.Z);
        const FRotator Rotation(0.0f, FMath::RandRange(0.0f, 360.0f), 0.0f);
        // 콜리전 겹치면 근처로 스폰
        if (AROPMonsterBase* Monster = SpawnEnemy(MonsterClass, FTransform(Rotation, Location),
            ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding, InitialBehavior))
        {
            return Monster;
        }
    }
    
    return nullptr;
}

bool AROPEnemySpawner::FindSpawnLocation(TSubclassOf<AROPMonsterBase> MonsterClass, FVector& OutLocation)
{
    // NavMesh 기능 사용을 위한 네비게이션 시스템 인스턴스 가져오기
    UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    
    if (!MonsterClass || !Nav)
    {
        UE_LOG(LogTemp, Warning, TEXT("FindSpawnLocation: 몬스터 클래스 혹은 네비게이션 시스템이 유효하지 않습니다!"));
        return false;
    }
    
    const AROPMonsterBase* CDO = MonsterClass->GetDefaultObject<AROPMonsterBase>();
    const UCapsuleComponent* Capsule = CDO->GetCapsuleComponent();
    const FNavAgentProperties Agent(Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight() * 2.0f);
    
    // MonsterClass에 해당하는 기본 적 액터의 크기에 맞는 NavMesh 선택
    // Editor의 Navigation관련 Supported Agent에 직접 추가 필요 (크기 지정해야 함)
    ANavigationData* NavData = Nav->GetNavDataForProps(Agent, GetActorLocation());
    if (!NavData)
    {
        UE_LOG(LogTemp, Warning, TEXT("FindSpawnLocation: Supported Agent가 없습니다!"));
        return false;
    }
    
    // 랜덤 위치 찾기
    for (int32 ix = 0; ix < MaxSpawnTryCount; ++ix)
    {
        FNavLocation TargetLocation;
        // 에디터에서 지정한 구형 범위 내에 랜덤 위치가 있는지 확인
        if (!Nav->GetRandomReachablePointInRadius(GetActorLocation(), SpawnRangeRadius, TargetLocation, NavData))
        {
            continue;
        }
       
        // 유효한 랜덤 위치 찾으면 해당 위치를 OutLocation으로 반환
        if (IsRandomLocationValidate(MonsterClass, TargetLocation, OutLocation))
        {
            return true;
        }
    }
    
    return false;
}

bool AROPEnemySpawner::IsRandomLocationValidate(TSubclassOf<AROPMonsterBase> MonsterClass,
    const FNavLocation& TargetLocation, FVector& OutLocation)
{
    if (!MonsterClass)
    {
        return false;
    }
    
    const AROPMonsterBase* CDO = MonsterClass->GetDefaultObject<AROPMonsterBase>();
    const UCapsuleComponent* Capsule = CDO->GetCapsuleComponent();
    const float Radius = Capsule->GetScaledCapsuleRadius();
    const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
    
    // 에디터에서 지정한 스폰 반경 내에 스폰되었는지 검사
    if (FVector::Dist2D(TargetLocation, GetActorLocation()) > SpawnRangeRadius)
    {
        UE_LOG(LogTemp, Warning, TEXT("IsRandomLocationValidate: 거리가 너무 멉니다!"));
        return false;
    }
    
    const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
    FCollisionQueryParams Params(SCENE_QUERY_STAT(EnemySpawnValidate), false, this);
    
    const FVector Start = TargetLocation.Location + FVector(0.0f, 0.0f, HalfHeight);
    FHitResult OutHit;
    const float SweepTraceHeight = CDO->GetCharacterMovement()->MaxStepHeight;
    
    static const FName SpawnQueryProfile(TEXT("ROPEnemySpawnQuery"));
    
    // 다른 충돌체와 겹쳐있는지, 메시가 바닥에 붙었는지, 경사 정도가 설 수 있는 정도의 경사인지 확인
    const bool bHit = GetWorld()->SweepSingleByProfile(OutHit,
        Start+FVector(0.0f, 0.0f, SweepTraceHeight), Start-FVector(0.0f, 0.0f, SweepTraceHeight),
        FQuat::Identity, SpawnQueryProfile, Shape, Params);
    
    // bStartPenetrating: 시작부터 콜리전이 겹치면(벽에 끼는 등) 위치 불가
    if (!bHit || OutHit.bStartPenetrating)
    {
        UE_LOG(LogTemp, Warning, TEXT("IsRandomLocationValidate: 콜리전이 겹쳤습니다!"));
        return false;
    }
    
    // 경사면이 설 수 있는 정도의 경사면인지 검사
    if (OutHit.ImpactNormal.Z < CDO->GetCharacterMovement()->GetWalkableFloorZ())
    {
        UE_LOG(LogTemp, Warning, TEXT("IsRandomLocationValidate: 스폰이 불가한 경사입니다!"));
        return false;
    }
    
    // 다른 캐릭터와 겹친 경우 스폰 불가 판정s
    if (Cast<APawn>(OutHit.GetActor()))
    {
        UE_LOG(LogTemp, Warning, TEXT("IsRandomLocationValidate: 다른 캐릭터와 겹쳤습니다!"));
        return false;
    }
    
    // 바닥면으로부터 위치가 크게 어긋나면 올라갈 수 없는 위치에 있다고 판정 (장식품 위 등)
    if (FMath::Abs(OutHit.ImpactPoint.Z - TargetLocation.Location.Z) > MaxFloorHeightDiff)
    {
        UE_LOG(LogTemp, Warning, TEXT("IsRandomLocationValidate: 바닥과 거리가 너무 멉니다!"));
        return false;
    }
    
    OutLocation = OutHit.Location;
    return true;
}
