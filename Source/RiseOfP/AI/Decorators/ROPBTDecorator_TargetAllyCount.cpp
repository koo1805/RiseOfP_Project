// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPBTDecorator_TargetAllyCount.h"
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
    NodeName = TEXT("타겟 주위 몬스터 수 고려");
}

bool UROPBTDecorator_TargetAllyCount::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    const AROPMonsterBase* Self = AIController ? Cast<AROPMonsterBase>(AIController->GetPawn()) : nullptr;
    const UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    if (!Self || !BBComp)
    {
        return false;
    }

    /* 0이면 물러나지 않는 몬스터 */
    const int32 PassiveAllyCount = Self->GetPassiveAllyCount();
    if (PassiveAllyCount <= 0)
    {
        return false;
    }

    if (bOnlyAfterSkill)
    {
        const UROPMonsterSkillComponent* SkillComponent = Self->GetMonsterSkillComponent();
        if (!SkillComponent || !SkillComponent->HasUsedSkillSinceRest())
        {
            return false;
        }
    }

    const AActor* Target = Cast<AActor>(BBComp->GetValueAsObject(BBKey::TargetActorKey));
    if (!Target)
    {
        return false;
    }

    const int32 Count = CountAlliesNearTarget(*Self, *Target);
    const bool bCrowded = Count >= PassiveAllyCount;

    if (UROPMonsterSkillComponent::IsDebugLogEnabled())
    {
        UE_LOG(LogROPCharacter, Log, TEXT("[MonsterSkill] [%s] allies near target %d / %d%s"),
            *GetNameSafe(Self), Count, PassiveAllyCount, bCrowded ? TEXT(" : step back") : TEXT(""));
    }

    return bCrowded;
}

FString UROPBTDecorator_TargetAllyCount::GetStaticDescription() const
{
    return FString::Printf(TEXT("%s\nallies within %.0f cm of target >= PassiveAllyCount (DT_MonsterStats)%s"),
        *Super::GetStaticDescription(), CheckRadius, bOnlyAfterSkill ? TEXT("\nonly after using a skill") : TEXT(""));
}

int32 UROPBTDecorator_TargetAllyCount::CountAlliesNearTarget(const APawn& Self, const AActor& Target) const
{
    const UWorld* World = Self.GetWorld();
    if (!World)
    {
        return 0;
    }

    FCollisionQueryParams Params(SCENE_QUERY_STAT(TargetAllyCount), false);
    Params.AddIgnoredActor(&Self);
    Params.AddIgnoredActor(&Target);

    TArray<FOverlapResult> Overlaps;
    World->OverlapMultiByObjectType(
        Overlaps,
        Target.GetActorLocation(),
        FQuat::Identity,
        FCollisionObjectQueryParams(ECC_Pawn),
        FCollisionShape::MakeSphere(CheckRadius),
        Params);

    /* 한 몬스터의 컴포넌트 여러 개가 걸릴 수 있어 액터 단위로 센다 */
    TSet<const AROPMonsterBase*> Allies;
    for (const FOverlapResult& Overlap : Overlaps)
    {
        const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(Overlap.GetActor());
        if (!IsValid(Monster) || Monster->IsDownedOrDead())
        {
            continue;
        }

        /* 다른 플레이어와 싸우는 몬스터는 세지 않는다 */
        const AAIController* AllyController = Cast<AAIController>(Monster->GetController());
        const UBlackboardComponent* AllyBlackboard = AllyController ? AllyController->GetBlackboardComponent() : nullptr;
        if (AllyBlackboard && AllyBlackboard->GetValueAsObject(BBKey::TargetActorKey) == &Target)
        {
            Allies.Add(Monster);
        }
    }

    return Allies.Num();
}
