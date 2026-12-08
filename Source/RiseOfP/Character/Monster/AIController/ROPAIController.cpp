// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAIController.h"
#include <Character/ROPCharacterBase.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <BehaviorTree/BehaviorTree.h>
#include <Perception/AIPerceptionComponent.h>
#include <Perception/AISenseConfig_Sight.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGlobalEnums.h>


AROPAIController::AROPAIController()
{
    PerceptionComp = CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("AIPerception"));
    SetPerceptionComponent(*PerceptionComp);

    // 시야 센싱으로 설정
    UAISenseConfig_Sight* SightConfig = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("SightConfig"));
    checkf(SightConfig, TEXT("[%s] SightConfig is nullptr."), LOG_CALLINFO);

    SightConfig->DetectionByAffiliation.bDetectNeutrals = true;
    PerceptionComp->ConfigureSense(*SightConfig);
    PerceptionComp->SetDominantSense(SightConfig->GetSenseImplementation());
}

void AROPAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);
    RunAI();
}

void AROPAIController::OnUnPossess()
{
    StopAI();
    CandidateCharacter.Reset();
    Super::OnUnPossess();
}

UBehaviorTree* AROPAIController::FindBehaviorTree() const
{
    if (const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(GetPawn()))
    {
        if (UBehaviorTree* MonsterTree = Monster->GetBehaviorTree())
        {
            return MonsterTree;
        }
    }
    return DefaultBTAsset;
}

void AROPAIController::RunAI()
{
    UBehaviorTree* TreeToRun = FindBehaviorTree();
    if (!TreeToRun)
    {
        ROP_LOG(LogROPCharacter, Warning, TEXT("[%s] BehaviorTree가 지정되지 않음."), *GetNameSafe(GetPawn()));
        return;
    }

    // RunBehaviorTree가 트리 에셋의 블랙보드로 블랙보드 컴포넌트를 준비한다.
    const bool bRunResult = RunBehaviorTree(TreeToRun);
    ensureAlways(bRunResult);

    // 플레이어 감지 델리게이트 추가 (RunAI를 다시 불러도 중복 연결되지 않게)
    PerceptionComp->OnPerceptionUpdated.AddUniqueDynamic(this, &AROPAIController::PerceptionUpdated);
    SetGenericTeamId(static_cast<uint8>(TeamId::Monster));
}

void AROPAIController::StopAI()
{
    UBehaviorTreeComponent* BTComponent = Cast<UBehaviorTreeComponent>(BrainComponent);
    if (BTComponent)
    {
        BTComponent->StopTree();
    }
}

void AROPAIController::PerceptionUpdated(const TArray<AActor*>& Actors)
{
    // 감지 상태가 바뀔 때마다(보임·놓침 모두) 지금 감지 중인 플레이어로 목록을 다시 만든다.
    TArray<AActor*> PerceivedActors;
    PerceptionComp->GetCurrentlyPerceivedActors(nullptr, PerceivedActors);

    CandidateCharacter.Reset();
    for (AActor* Actor : PerceivedActors)
    {
        AROPCharacterBase* TargetCharacter = Cast<AROPCharacterBase>(Actor);
        if (IsValid(TargetCharacter))
        {
            CandidateCharacter.AddUnique(TargetCharacter);
        }
    }
}

