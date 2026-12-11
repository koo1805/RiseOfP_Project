// Fill out your copyright notice in the Description page of Project Settings.


#include "ROPAIController.h"
#include <BehaviorTree/BehaviorTree.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <Perception/AIPerceptionComponent.h>

#include <Character/ROPCharacterBase.h>
#include <Character/Monster/ROPMonsterBase.h>
#include <Perception/AISenseConfig_Sight.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <GlobalDefines/ROPGlobalEnums.h>
#include <AI/Defines/ROPAIConsts.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Data/MonsterSkill/ROPMonsterSkillSetData.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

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

    // 트리를 시작하기 전에 블랙보드를 먼저 준비하고 몬스터의 시작 행동을 넣는다
    // (트리가 시작되면 루트 데코레이터가 바로 평가되므로 그 전에 값이 있어야 한다).
    // RunBehaviorTree는 같은 블랙보드 에셋이면 이 컴포넌트를 그대로 쓴다.
    if (TreeToRun->BlackboardAsset)
    {
        UBlackboardComponent* BlackboardComp = nullptr;
        UseBlackboard(TreeToRun->BlackboardAsset, BlackboardComp);
        WriteInitialBehavior();
    }

    // 초기 쿨타임 설정
    InitializedCooldown();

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

void AROPAIController::InitializedCooldown()
{
    // 후보 모음 가져오기
    if (!SkillsData)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("설정된 스킬 데이터가 없음!"));
        return;
    }

    const TArray<FROPSkillCandidate>& NormalSkills = SkillsData->NormalCandidates;
    const TArray<FROPSkillCandidate>& SpecialSkills = SkillsData->SpecialCandidates;
    UROPMonsterSkillComponent* MonsterSkillComponent = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(GetPawn());

    // 초기 쿨타임 설정하기 
    if (!NormalSkills.IsEmpty())
    {
        for (const FROPSkillCandidate& Skill : NormalSkills)
        {
            if (MonsterSkillComponent)
            {
                MonsterSkillComponent->InitializedSkillCooldown(Skill.Skill);
            }
        }
    }
    
    if (!SpecialSkills.IsEmpty())
    {
        for (const FROPSkillCandidate& Skill : SpecialSkills)
        {
            if (MonsterSkillComponent)
            {
                MonsterSkillComponent->InitializedSkillCooldown(Skill.Skill);
            }
        }
    }
}


void AROPAIController::WriteInitialBehavior()
{
    UBlackboardComponent* BlackboardComp = GetBlackboardComponent();
    if (!BlackboardComp || InitialBehaviorKeyName.IsNone()
        || BlackboardComp->GetKeyID(InitialBehaviorKeyName) == FBlackboard::InvalidKey)
    {
        // 이 트리의 블랙보드에 키가 없으면 시작 행동을 쓰지 않는 트리
        return;
    }

    const AROPMonsterBase* Monster = Cast<AROPMonsterBase>(GetPawn());
    const EROPMonsterInitialBehavior Behavior = Monster ? Monster->GetInitialBehavior() : EROPMonsterInitialBehavior::None;
    BlackboardComp->SetValueAsEnum(InitialBehaviorKeyName, static_cast<uint8>(Behavior));
}
