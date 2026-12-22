// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Services/ROPBTService_UpdateCombatState.h"
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <GlobalDefines/ROPGameplayTags.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/ROPCharacterBase.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Monster/AIController/ROPAIController.h>
#include <Character/Components/ROPMonsterSkillComponent.h>
#include <Character/Monster/ROPMonsterBase.h>

UROPBTService_UpdateCombatState::UROPBTService_UpdateCombatState(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("홈 위치와 몬스터 간 거리 체크");

    bNotifyTick = true;

    Interval = 0.5f;
    RandomDeviation = 0.1f;
}

void UROPBTService_UpdateCombatState::TickNode(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory,
    float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    const AROPAIController* AIController =
        Cast<AROPAIController>(OwnerComp.GetAIOwner());

    AROPMonsterBase* Monster = AIController ? Cast<AROPMonsterBase>(AIController->GetPawn()) : nullptr;

    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();

    if (!Monster || !BBComp || !BBComp->IsVectorValueSet(BBKey::HomeLocationKey))
    {
        return;
    }

    const FVector HomeLocation = BBComp->GetValueAsVector(BBKey::HomeLocationKey);

    const bool bIsReturning = BBComp->GetValueAsBool(BBKey::IsReturningKey);

    // 현재 집과의 거리
    const float HomeDistance = FVector::Dist2D(Monster->GetActorLocation(), HomeLocation);

    // 복귀하기 위한 최소 거리
    const float ReturnDistance = Monster->GetReturnDistance();

    /* 복귀 시작 */
    if (!bIsReturning)
    {
        if (HomeDistance >= ReturnDistance)
        {
            BBComp->SetValueAsBool(BBKey::IsReturningKey, true);
            return;
        }

        if (BBComp->GetValueAsBool(BBKey::IsOpeningStandoffKey))
        {
            UpdateOpeningStandoff(Monster, BBComp);
        }

        return;
    }

    /* 복귀 완료 */
    if (HomeDistance <= HomeAcceptanceRadius)
    {
        // 타겟 정보 초기화
        BBComp->ClearValue(BBKey::TargetActorKey);

        BBComp->SetValueAsFloat(
            BBKey::TargetDistanceKey,
            TNumericLimits<float>::Max());

        BBComp->SetValueAsFloat(
            BBKey::TargetAngleKey,
            TNumericLimits<float>::Max());

        // 전투 종료 및 쿨타임 초기화
        if (UROPMonsterSkillComponent* SkillComp =
            UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster))
        {
            SkillComp->EndCombat();
        }

        // 복귀 상태 해제
        BBComp->SetValueAsBool(BBKey::IsReturningKey, false);

        return;
    }

    /* 재전투 가능 범위 */
    const float ReEngageDistance = ReturnDistance - ReCombatDistance;

    // 몬스터가 재전투 범위 밖이면 복귀 유지
    if (HomeDistance > ReEngageDistance)
    {
        return;
    }

    AActor* TargetActor = Cast<AActor>(
        BBComp->GetValueAsObject(BBKey::TargetActorKey));

    if (!IsValid(TargetActor))
    {
        return;
    }

    // 타겟이 재전투 범위 밖이면 복귀 유지
    const float TargetHomeDistance =
        FVector::Dist2D(TargetActor->GetActorLocation(), HomeLocation);

    if (TargetHomeDistance > ReEngageDistance)
    {
        return;
    }

    // 타겟과의 거리 검사
    const float TargetDistance =
        BBComp->GetValueAsFloat(BBKey::TargetDistanceKey);

    if (TargetDistance > ReCombatSightDistance)
    {
        return;
    }

    // 전방 180도 검사
    const float TargetAngle =
        BBComp->GetValueAsFloat(BBKey::TargetAngleKey);

    if (TargetAngle > 90.f && TargetAngle < 270.f)
    {
        return;
    }

    // 시야 확보 검사
    if (!AIController->LineOfSightTo(TargetActor))
    {
        return;
    }

    // 재전투 시작
    BBComp->SetValueAsBool(BBKey::IsReturningKey, false);
}

void UROPBTService_UpdateCombatState::UpdateOpeningStandoff(
    AROPMonsterBase* Monster,
    UBlackboardComponent* BBComp) const
{
    UROPMonsterSkillComponent* SkillComp =
        UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);

    if (!SkillComp)
    {
        return;
    }

    AActor* TargetActor = Cast<AActor>(BBComp->GetValueAsObject(BBKey::TargetActorKey));

    bool bTargetClose = false;

    /* 타깃과의 거리/높이를 가져온다. */
    if (IsValid(TargetActor))
    {
        const float TargetDistance = BBComp->GetValueAsFloat(BBKey::TargetDistanceKey);

        const float HeightDiff = FMath::Abs(
            Monster->GetActorLocation().Z - TargetActor->GetActorLocation().Z);

        bTargetClose =
            TargetDistance <= OpeningBreakDistance &&
            HeightDiff <= OpeningBreakHeight;
    }

    /* 타깃과의 거리가 특정 거리 미만이면 오프닝 키를 false로 변경. */
    if (SkillComp->IsSkillGlobalReady() || bTargetClose)
    {
        BBComp->SetValueAsBool(
            BBKey::IsOpeningStandoffKey, false);

        SkillComp->ClearGlobalCooldown();
    }
}
