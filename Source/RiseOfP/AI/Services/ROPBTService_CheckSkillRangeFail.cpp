// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Services/ROPBTService_CheckSkillRangeFail.h"
#include <Engine/World.h>
#include <AIController.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <Character/Components/ROPMonsterSkillComponent.h>
#include <AI/Defines/ROPAIConsts.h>
#include <AI/Tasks/ROPBTTask_StrafeAroundTarget.h>
#include <BehaviorTree/Blackboard/BlackboardKeyType_Bool.h>

UROPBTService_CheckSkillRangeFail::UROPBTService_CheckSkillRangeFail()
{
    NodeName = TEXT("선선택 스킬 사거리 정체 감지");
    // 타이머와 보고 상태를 멤버에 저장하므로 같은 BT를 쓰는 몬스터끼리 노드 인스턴스를 공유하지 않는다.
    bCreateNodeInstance = true;
    bNotifyTick = true;
    bNotifyCeaseRelevant = true;
    Interval = 0.1f;
    RandomDeviation = 0.f;
}

void UROPBTService_CheckSkillRangeFail::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);
    UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent();
    if (!BB || !BB->IsValidKey(BB->GetKeyID(BBKey::SkillRangeFailKey))
        || BB->GetKeyType(BB->GetKeyID(BBKey::SkillRangeFailKey)) != UBlackboardKeyType_Bool::StaticClass())
    {
        return;
    }

    const AAIController* AI = OwnerComp.GetAIOwner();
    const APawn* Pawn = AI ? AI->GetPawn() : nullptr;
    const auto* Skills = Pawn ? Pawn->FindComponentByClass<UROPMonsterSkillComponent>() : nullptr;

    const AActor* Target = Cast<AActor>(BB->GetValueAsObject(BBKey::TargetActorKey));

    // 대치이동 몽타주 중에는 순간적으로 속도가 0이 될 수 있어 실행 중인 태스크도 확인한다.
    const UBTNode* Active = OwnerComp.GetActiveNode();
    const bool bStrafing = Active && Active->IsA<UROPBTTask_StrafeAroundTarget>();

    // 현재 타겟에 대해 선택한 스킬이 있고 글쿨이 끝났을 때만 정체를 감지한다.
    // 수평 속도가 충분히 낮고, 최소 거리·최대 거리·각도 중 하나라도 만족하지 못하면 시간을 잰다.
    const bool bTracking = Skills && Skills->HasChosenSkillFor(Target)
        && Skills->IsSkillGlobalReady() && !bStrafing
        && Pawn->GetVelocity().SizeSquared2D() <= FMath::Square(StationarySpeed)
        && !Skills->IsChosenSkillInRange(Target);

    // 이동을 재개하거나 공격 범위에 들어오면 연속 정체가 끊긴다.
    // 도중에 스킬을 다시 뽑은 경우에도 이전 선택의 타이머와 실패 플래그를 지운다.
    if (!bTracking || TrackedRevision != Skills->GetChoiceRevision())
    {
        Deadline = -1.0;
        bReported = false;
        TrackedRevision = Skills ? Skills->GetChoiceRevision() : 0;
        if (BB->GetValueAsBool(BBKey::SkillRangeFailKey))
        {
            BB->SetValueAsBool(BBKey::SkillRangeFailKey, false);
        }
        // 새로 뽑은 스킬도 정체 조건을 만족하면 이번 틱부터 새 타이머를 시작한다.
        if (!bTracking)
        {
            return;
        }
    }

    // 매 틱 대기 시간을 다시 뽑으면 만료 시각이 계속 밀리므로 정체 시작 시 한 번만 정한다.
    const double Now = OwnerComp.GetWorld()->GetTimeSeconds();
    if (Deadline < 0.0)
    {
        Deadline = Now + FMath::FRandRange(MinWait, FMath::Max(MinWait, MaxWait));
    }
    // BT가 플래그를 읽고 지워도 같은 정체 구간에서 재선택을 반복 요청하지 않는다.
    if (!bReported && Now >= Deadline)
    {
        bReported = true;
        BB->SetValueAsBool(BBKey::SkillRangeFailKey, true);
    }
}

void UROPBTService_CheckSkillRangeFail::OnCeaseRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    // 이 분기를 벗어나면 틱도 멈추므로 여기서 정리한다. 다음 진입 시 이전 실패가 남지 않게 한다.
    Deadline = -1.0;
    bReported = false;
    if (UBlackboardComponent* BB = OwnerComp.GetBlackboardComponent())
    {
        if (BB->GetValueAsBool(BBKey::SkillRangeFailKey))
        {
            BB->SetValueAsBool(BBKey::SkillRangeFailKey, false);
        }
    }
    Super::OnCeaseRelevant(OwnerComp, NodeMemory);
}

