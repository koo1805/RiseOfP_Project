// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_TargetAllyCount.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <BehaviorTree/BehaviorTreeTypes.h>
#include <Engine/OverlapResult.h>
#include <CollisionQueryParams.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Character/Monster/ROPMonsterBase.h>

UROPBTDecorator_TargetAllyCount::UROPBTDecorator_TargetAllyCount(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("타깃 주위 몬스터가 많으면");
}

bool UROPBTDecorator_TargetAllyCount::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    // 블랙보드타겟가져와서, 타깃 주변 몬스터 몇마린지 트레이스. 
    // 가져올거: 블랙보드(타깃), MonsterBase로 캐스팅 가능하면 카운팅. 

    AAIController* AIController = OwnerComp.GetAIOwner();
    APawn* Self = AIController ? AIController->GetPawn() : nullptr;

    if (!Self)
    {
        return false;
    }

    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    if (!BBComp)
    {
        return false;
    }
    AActor* Target = Cast<AActor>(BBComp->GetValueAsObject(BBKey::TargetActorKey));
    if (!Target)
    {
        return false;
    }

    UWorld* World = OwnerComp.GetOwner()->GetWorld();
    if (!IsValid(World) || !World)
    {
        return false;
    }

    // 캐릭터 위치 사이 검사. 필요하면 공격 높이에 맞게 조정.
    const FVector TargetLocation = Target->GetActorLocation();

    FCollisionQueryParams Params(
        SCENE_QUERY_STAT(AttackObstacleCheck), false);

    // 자기 자신과 공격 대상은 차단물 검사에서 제외
    Params.AddIgnoredActor(Self);
    Params.AddIgnoredActor(Target);

    TArray<FOverlapResult> Overlaps;

    World->OverlapMultiByObjectType(
        Overlaps,
        TargetLocation,
        FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(CheckRadius),
        Params
    );

    TSet<AROPMonsterBase*> UniqueMonsters;

    for (const FOverlapResult& Hit : Overlaps)
    {
        AROPMonsterBase* Monster = Cast<AROPMonsterBase>(Hit.GetActor());

        if (!IsValid(Monster))
        {
            continue;
        }

        UniqueMonsters.Add(Monster);
    }

    const int32 Count = UniqueMonsters.Num();

    /* 검출된 몬스터가 해당 값보다 같거나 많으면 */
    if (Count >= AllyCount)
    {
        UE_LOG(LogTemp, Log, TEXT("1218Test[%s]: 주위몬스터: %d"), *GetNameSafe(Self), Count);
        return true;
    }

    return false;
}
