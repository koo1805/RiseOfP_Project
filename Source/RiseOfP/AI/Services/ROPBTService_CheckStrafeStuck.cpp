
#include "AI/Services/ROPBTService_CheckStrafeStuck.h"
#include <Engine/World.h>
#include <AIController.h>
#include <GameFramework/Pawn.h>
#include <BehaviorTree/BehaviorTreeComponent.h>

#include <GlobalDefines/ROPLogDefines.h>
#include <AI/Tasks/ROPBTTask_StrafeAroundTarget.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPMonsterSkillComponent.h>

UROPBTService_CheckStrafeStuck::UROPBTService_CheckStrafeStuck()
{
    NodeName = TEXT("대치 이동 정체 시 글쿨 해제");
    bCreateNodeInstance = true;
    bNotifyBecomeRelevant = true;
    bNotifyTick = true;
    Interval = 0.1f;
    RandomDeviation = 0.f;
}

void UROPBTService_CheckStrafeStuck::OnBecomeRelevant(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    Super::OnBecomeRelevant(OwnerComp, NodeMemory);
    // 이전 대치가 중단됐더라도 새 대치의 첫 틱부터 다시 측정한다.
    ReferenceTime = -1.0;
}

void UROPBTService_CheckStrafeStuck::TickNode(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
    Super::TickNode(OwnerComp, NodeMemory, DeltaSeconds);

    const UBTNode* Active = OwnerComp.GetActiveNode();
    const AAIController* AI = OwnerComp.GetAIOwner();
    const APawn* Monster = AI ? AI->GetPawn() : nullptr;
    if (!Active || !Active->IsA<UROPBTTask_StrafeAroundTarget>() || !IsValid(Monster) || !Monster->HasAuthority())
    {
        ReferenceTime = -1.0;
        return;
    }

    UROPMonsterSkillComponent* Skills = UROPGameplayFunctionLibrary::GetMonsterSkillComponent(Monster);
    if (!Skills || Skills->IsSkillGlobalReady())
    {
        ReferenceTime = -1.0;
        return;
    }

    // 몽타주의 발 디딤이나 벽 앞의 미세한 흔들림에 영향받지 않도록 누적 경로 대신 변위를 검사한다.
    const FVector Location = Monster->GetActorLocation();
    const double Now = OwnerComp.GetWorld()->GetTimeSeconds();
    const double Distance = FVector::Dist2D(ReferenceLocation, Location);
    if (ReferenceTime < 0.0 || Distance >= MinMovementDistance)
    {
        ReferenceLocation = Location;
        ReferenceTime = Now;
        return;
    }

    if (Now - ReferenceTime >= HoldingTime)
    {
        if (UROPMonsterSkillComponent::IsDebugLogEnabled())
        {
            UE_LOG(LogROPCharacter, Log, TEXT("[StrafeStuck] %s moved %.1f cm in %.2f s, clearing global cooldown"),
                *GetNameSafe(Monster), Distance, Now - ReferenceTime);
        }

        // IsGlobalCooltime의 Self Abort가 대치 태스크와 몽타주를 함께 정리한다.
        ReferenceTime = -1.0;
        Skills->ClearGlobalCooldown();
    }
}
