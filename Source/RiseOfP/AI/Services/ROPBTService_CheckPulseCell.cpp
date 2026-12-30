// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Services/ROPBTService_CheckPulseCell.h"
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <AbilitySystemComponent.h>
#include <AbilitySystemGlobals.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGameplayTags.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTService_CheckPulseCell::UROPBTService_CheckPulseCell(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("플레이어가 펄스전지를 먹었는지 체크");
    bCreateNodeInstance = true;
    bNotifyTick = true;
    bNotifyCeaseRelevant = true;

    Interval = 0.1f;
    RandomDeviation = 0.f;
}

void UROPBTService_CheckPulseCell::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster)
    {
        return;
    }

    UROPMonsterSkillComponent* SkillComp = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!SkillComp)
    {
        return;
    }
    const FGameplayTag PulseTag = ROPGameplayTags::State_Monster_Pulse;

    const FName TimerName = TEXT("PulseTimer");
    const UBlackboardComponent* Blackboard = OwnerComp.GetBlackboardComponent();
    if (!Blackboard)
    {
        return;
    }

    AActor* TargetActor = Cast<AActor>(Blackboard->GetValueAsObject(BBKey::TargetActorKey));

    // 대응 가능 시간 만료
    if (SkillComp->IsTimerElapsed(TimerName))
    {
        SkillComp->RemoveMonsterStateTag(PulseTag);
        SkillComp->ClearTimer(TimerName);
    }

    // 타깃 변경 시 이전 감지 상태 초기화
    if (PreviousTarget.Get() != TargetActor)
    {
        PreviousTarget = TargetActor;
        bWasUsingPulseCell = false;
    }

    // 타깃의 ASC 가져오기
    UAbilitySystemComponent* TargetASC = TargetActor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(TargetActor) : nullptr;
    const bool bUsingPulseCell = TargetASC && TargetASC->HasMatchingGameplayTag(ROPGameplayTags::State_Action_Item_PulseCell);

    // 펄스전지 사용 시작 순간에만 태그 부여
    if (bUsingPulseCell && !bWasUsingPulseCell)
    {
        SkillComp->AddMonsterStateTag(PulseTag);
        SkillComp->StartTimer(TimerName, PulseDuration, PulseDuration);
    }

    bWasUsingPulseCell = bUsingPulseCell;
}

void UROPBTService_CheckPulseCell::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    Super::OnCeaseRelevant(OwnerComp, NodeMemory);

    PreviousTarget.Reset();
    bWasUsingPulseCell = false;

    AAIController* AIController = OwnerComp.GetAIOwner();
    AActor* Monster = AIController ? AIController->GetPawn() : nullptr;

    if (!Monster)
    {
        return;
    }
    if (UROPMonsterSkillComponent* SkillComp = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster))
    {
        const FGameplayTag PulseTag = ROPGameplayTags::State_Monster_Pulse;
        SkillComp->RemoveMonsterStateTag(PulseTag);
        SkillComp->ClearTimer(TEXT("PulseTimer"));
    }
}
