// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_StrafeAroundTarget.h"
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <Character/Components/ROPMoveMontageComponent.h>
#include <AI/Defines/ROPAIConsts.h>
#include <AIController.h>
#include <Animation/AnimMontage.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <BehaviorTree/BlackboardComponent.h>
#include <GameFramework/Character.h>
#include <Engine/World.h>

UROPBTTask_StrafeAroundTarget::UROPBTTask_StrafeAroundTarget(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("Strafe Around Target(ROP)");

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

    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    if (!Character)
    {
        return EBTNodeResult::Failed;
    }

    UROPMoveMontageComponent* MontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character);
    if (!MontageComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPMoveMontageComponent"), *GetNameSafe(Character));
        return EBTNodeResult::Failed;
    }

    // 가까우면 후방, 그 외에는 좌우 중 한 방향을 선택한다.
    UAnimMontage* Montage = nullptr;
    if (FVector::Dist(TargetActor->GetActorLocation(), Character->GetActorLocation()) < 100.0f)
    {
        Montage = ResolveMontage(Character, BackActionName, BackMovingMontage);
    }
    else if (FMath::RandBool())
    {
        Montage = ResolveMontage(Character, LeftActionName, LeftMovingMontage);
    }
    else
    {
        Montage = ResolveMontage(Character, RightActionName, RightMovingMontage);
    }

    if (!Montage)
    {
        return EBTNodeResult::Failed;
    }

    // 몽타주 종료 시 호출할 델리게이트
    TWeakObjectPtr<UBehaviorTreeComponent> WeakOwnerComp(&OwnerComp);
    FSimpleDelegate OnInterrupted = FSimpleDelegate::CreateWeakLambda(this, [this, WeakOwnerComp]()
        {
            UBehaviorTreeComponent* Comp = WeakOwnerComp.Get();
            if (Comp && Comp->GetTaskStatus(this) == EBTTaskStatus::Active)
            {
                FinishLatentTask(*Comp, EBTNodeResult::Failed);
            }
        });

    // 같은 몽타주는 컴포넌트가 재시작 없이 재생 속도와 끊김 콜백을 갱신한다.
    if (!MontageComp->PlayMoveMontage(Montage, PlayRate, StopBlendOutTime, OnInterrupted))
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] Failed to play MoveMontage %s"), *GetNameSafe(Character), *GetNameSafe(Montage));
        return EBTNodeResult::Failed;
    }

    SelectMontage = Montage;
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

UAnimMontage* UROPBTTask_StrafeAroundTarget::ResolveMontage(
    const ACharacter* Character, FName ActionName, UAnimMontage* FallbackMontage) const
{
    if (!ActionName.IsNone())
    {
        if (const UROPActionGroupComponent* ActionGroupComp = UROPGameplayFunctionLibrary::GetActionGroupComponent(Character))
        {
            if (UAnimMontage* Montage = ActionGroupComp->GetMontage(ActionName))
            {
                return Montage;
            }
        }
    }
    return FallbackMontage;
}

void UROPBTTask_StrafeAroundTarget::StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    
    if (!Character || !SelectMontage)
    {
        return;
    }

    /* 이 태스크가 튼 몽타주가 지금 이동 몽타주일 때만 멈춘다 (멈춤도 복제됨) */
    if (UROPMoveMontageComponent* MontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character))
    {
        MontageComp->StopMoveMontage(SelectMontage);
    }
}
