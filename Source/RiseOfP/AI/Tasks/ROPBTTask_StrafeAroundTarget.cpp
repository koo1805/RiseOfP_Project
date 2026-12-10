// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_StrafeAroundTarget.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPMoveMontageComponent.h>
#include <AI/Defines/ROPAIStructs.h>

#include <AIController.h>
#include <Animation/AnimInstance.h>
#include <Components/SkeletalMeshComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <GameFramework/Character.h>
#include <Math/SHMath.h>
#include <Engine/World.h>




UROPBTTask_StrafeAroundTarget::UROPBTTask_StrafeAroundTarget(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("Strafe Around Target(ROP)");

    // 어차피 한 마리밖에 없으니..
    bCreateNodeInstance = true;
    bNotifyTaskFinished = true;
}

EBTNodeResult::Type UROPBTTask_StrafeAroundTarget::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    // 검증 거친 후 몽타주 재생하기 
    UBlackboardComponent* BBComp = OwnerComp.GetBlackboardComponent();
    if (!BBComp)
    {
        return EBTNodeResult::Failed;
    }
    // 타깃 위치
    AActor* TargetActor = Cast<AActor>(BBComp->GetValueAsObject(BBKey::TargetActorKey));
    if (!TargetActor)
    {
        return EBTNodeResult::Failed;
    }
    FVector TargetActorPosition =TargetActor->GetActorLocation();

    // 본인 위치 
    AAIController* AIController = OwnerComp.GetAIOwner();
    APawn* SelfPawn = AIController ? AIController->GetPawn() : nullptr;
    if (!SelfPawn)
    {
        return EBTNodeResult::Failed;
    }
    FVector SelfPosition = SelfPawn->GetActorLocation();
    FVector SelfRightVector = SelfPawn->GetActorRightVector();

    // 플레이어와 너무 가까이 있으면 후방 이동. 
    if (FVector::Dist(TargetActorPosition, SelfPosition) < 100.0f)
    {
        if (!BackMovingMontage)
        {
            return EBTNodeResult::Failed;
        }

        SelectMontage = BackMovingMontage;
    }
    else
    {
        SelectMontage = FMath::RandBool() ? LeftMovingMontage : RightMovingMontage;
    }

    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    UROPMoveMontageComponent* MontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character);
    if (!MontageComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPMoveMontageComponent"), *GetNameSafe(Character));
        return EBTNodeResult::Failed;
    }
    // 몽타주 가져오기
    UAnimMontage* Montage = ResolveMontage(Character);
    if (!Montage)
    {
        return EBTNodeResult::Failed;
    }

    const EBTNodeResult::Type Result = Super::ExecuteTask(OwnerComp, NodeMemory);

    // 몽타주 종료 시 호출할 델리게이트
    TWeakObjectPtr<UBehaviorTreeComponent> WeakOwnerComp(&OwnerComp);
    FSimpleDelegate OnInterrupted = FSimpleDelegate::CreateWeakLambda(this, [this, WeakOwnerComp]()
        {
            UBehaviorTreeComponent* Comp = WeakOwnerComp.Get();
            if (Comp && Comp->GetActiveNode() == this)
            {
                FinishLatentTask(*Comp, EBTNodeResult::Failed);
            }
        });

    /* 경로만 바뀌어 다시 실행되는 경우 이미 재생 중이면 처음부터 다시 틀지 않는다 (끊김 콜백도 그대로 걸려 있음) */
    // And 몽타주 실행. 
    if (!MontageComp->IsMoveMontagePlaying(Montage) &&
        !MontageComp->PlayMoveMontage(Montage, PlayRate, StopBlendOutTime, OnInterrupted))
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] Failed to play MoveMontage %s"), *GetNameSafe(Character), *GetNameSafe(Montage));
        return EBTNodeResult::Failed;
    }

    OwnerComp.GetWorld()->GetTimerManager().SetTimer(
        TimeHandle,
        FTimerDelegate::CreateWeakLambda(
            this,
            [this, WeakOwnerComp]()
            {
                UBehaviorTreeComponent* Comp = WeakOwnerComp.Get();

                if (Comp && Comp->GetTaskStatus(this) == EBTTaskStatus::Active)
                {
                    FinishLatentTask(*Comp, EBTNodeResult::Succeeded);
                }
            }),
        PlayTime,
        false
    );

    return EBTNodeResult::InProgress;

}

void UROPBTTask_StrafeAroundTarget::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
    StopMoveMontage(OwnerComp);
    Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);

    OwnerComp.GetWorld()->GetTimerManager().ClearTimer(TimeHandle);
    SelectMontage = nullptr;
}

UAnimMontage* UROPBTTask_StrafeAroundTarget::ResolveMontage(const ACharacter* Character) const
{
    if (SelectMontage)
    {
        return SelectMontage;
    }
    return nullptr;
}

void UROPBTTask_StrafeAroundTarget::StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    
    UAnimMontage* Montage = Character ? ResolveMontage(Character) : nullptr;
    if (!Montage)
    {
        return;
    }

    /* 이 태스크가 튼 몽타주가 지금 이동 몽타주일 때만 멈춘다 (멈춤도 복제됨) */
    if (UROPMoveMontageComponent* MontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character))
    {
        MontageComp->StopMoveMontage(Montage);
    }
}