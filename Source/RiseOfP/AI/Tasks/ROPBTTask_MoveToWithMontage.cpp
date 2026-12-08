// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_MoveToWithMontage.h"
#include <AIController.h>
#include <Animation/AnimMontage.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <GameFramework/Character.h>
#include <Character/ROPCharacterBase.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/Components/ROPMoveMontageComponent.h>

UROPBTTask_MoveToWithMontage::UROPBTTask_MoveToWithMontage(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("Move To With Montage");

    /* 경로 방향으로 몸을 돌리려면 스트레이프를 끈다 (이동 포커스가 다음 경로 지점을 바라봄) */
    bAllowStrafe = false;

    ActionName = TEXT("Walk");
    PlayRate = 1.f;
    StopBlendOutTime = 0.25f;
}

EBTNodeResult::Type UROPBTTask_MoveToWithMontage::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    /*
     * 이동을 시작하기 전에 확인: 이동 몽타주 컴포넌트와 몽타주가 없으면 루트 모션 없이 미끄러지므로 아예 실패.
     */
    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character);
    if (!MoveMontageComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPMoveMontageComponent"), *GetNameSafe(Character));
        return EBTNodeResult::Failed;
    }

    UAnimMontage* Montage = ResolveMontage(Character);
    if (!Montage)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] Can't Find MoveMontage.. (ActionName : %s)"), *GetNameSafe(Character), *ActionName.ToString());
        return EBTNodeResult::Failed;
    }

    const EBTNodeResult::Type Result = Super::ExecuteTask(OwnerComp, NodeMemory);

    /* 이미 도착했거나 경로가 없으면 몽타주를 틀지 않는다 */
    if (Result != EBTNodeResult::InProgress)
    {
        return Result;
    }

    /* 경로만 바뀌어 다시 실행되는 경우 이미 재생 중이면 처음부터 다시 틀지 않는다 (끊김 콜백도 그대로 걸려 있음) */
    if (MoveMontageComp->IsMoveMontagePlaying(Montage))
    {
        return Result;
    }

    /* 몽타주를 못 틀면 이동도 실패로 끝낸다 (MoveTo의 이동 태스크는 노드가 끝날 때 같이 끝남) */
    if (!PlayMoveMontage(OwnerComp, Character, Montage))
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] Failed to play MoveMontage %s"), *GetNameSafe(Character), *GetNameSafe(Montage));
        return EBTNodeResult::Failed;
    }
    return Result;
}

void UROPBTTask_MoveToWithMontage::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
    StopMoveMontage(OwnerComp);

    Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

FString UROPBTTask_MoveToWithMontage::GetStaticDescription() const
{
    const FString MontageDesc = MoveMontage ? MoveMontage->GetName() : FString::Printf(TEXT("Action: %s"), *ActionName.ToString());
    return FString::Printf(TEXT("%s\nMontage: %s (x%.2f)"), *Super::GetStaticDescription(), *MontageDesc, PlayRate);
}

UAnimMontage* UROPBTTask_MoveToWithMontage::ResolveMontage(const ACharacter* Character) const
{
    if (MoveMontage)
    {
        return MoveMontage;
    }

    const UROPActionGroupComponent* ActionGroupComp = UROPGameplayFunctionLibrary::GetActionGroupComponent(Character);
    return (ActionGroupComp && !ActionName.IsNone()) ? ActionGroupComp->GetMontage(ActionName) : nullptr;
}

bool UROPBTTask_MoveToWithMontage::PlayMoveMontage(UBehaviorTreeComponent& OwnerComp, ACharacter* Character, UAnimMontage* Montage) const
{
    /*
     * 이동 몽타주 컴포넌트로 재생해야 클라이언트로 복제된다 (ACharacter::PlayAnimMontage는 복제되지 않음).
     * 끊김 콜백(PlayMontageAndWait의 OnInterrupted): 공격·피격 등 다른 몽타주가 덮어쓰면 루트 모션이 사라져
     * MoveTo가 걷기 속도로 미끄러지므로 이동 태스크를 실패로 끝낸다. 노드는 여러 AI가 공유하는 템플릿이라
     * 소유 BT 컴포넌트를 약참조로 잡고, 그 BT에서 이 노드가 아직 실행 중일 때만 끝낸다.
     */
    UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character);
    if (!MoveMontageComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPMoveMontageComponent (move montage is not replicated)"), *GetNameSafe(Character));
        return false;
    }

    TWeakObjectPtr<UBehaviorTreeComponent> WeakOwnerComp(&OwnerComp);
    FSimpleDelegate OnInterrupted = FSimpleDelegate::CreateWeakLambda(this, [this, WeakOwnerComp]()
    {
        UBehaviorTreeComponent* Comp = WeakOwnerComp.Get();
        if (Comp && Comp->GetActiveNode() == this)
        {
            FinishLatentTask(*Comp, EBTNodeResult::Failed);
        }
    });

    return MoveMontageComp->PlayMoveMontage(Montage, PlayRate, StopBlendOutTime, OnInterrupted);
}

void UROPBTTask_MoveToWithMontage::StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    UAnimMontage* Montage = Character ? ResolveMontage(Character) : nullptr;
    if (!Montage)
    {
        return;
    }

    /* 이 태스크가 튼 몽타주가 지금 이동 몽타주일 때만 멈춘다 (멈춤도 복제됨) */
    if (UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character))
    {
        MoveMontageComp->StopMoveMontage(Montage);
    }
}
