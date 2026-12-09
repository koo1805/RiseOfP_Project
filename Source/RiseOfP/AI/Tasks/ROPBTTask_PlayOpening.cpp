// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_PlayOpening.h"
#include <AIController.h>
#include <GameFramework/Character.h>
#include <Character/Components/ROPMoveMontageComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GlobalDefines/ROPLogDefines.h>
#include <Character/Components/ROPActionGroupComponent.h>
#include <BehaviorTree/BlackboardComponent.h>

#include <Animation/AnimInstance.h>
#include <Components/SkeletalMeshComponent.h>

namespace
{
    const FName TargetActorKey(TEXT("TargetActor"));
    const FName OpeningSectionKey(TEXT("End"));
    const FName IsOpeningKey(TEXT("bIsOpening"));
    const FName IsOpeningStaredKey(TEXT("bIsOpeningStarted"));
    const FName SelectOpeningMontageKey(TEXT("SelectOpeningMontage"));
}

UROPBTTask_PlayOpening::UROPBTTask_PlayOpening(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
}

EBTNodeResult::Type UROPBTTask_PlayOpening::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    // 오프닝 몽타주를 재생한다. 
    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;

    UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();
    if (!BlackboardComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPBlackBoardComponent"), *GetNameSafe(Character));
        return EBTNodeResult::Failed;
    }

    // 현재 오프닝 End 섹션 진행중이면 건너뛰기
    if (BlackboardComp->GetValueAsBool(IsOpeningStaredKey))
    {
        return EBTNodeResult::Succeeded;
    }

    UROPMoveMontageComponent* MontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Character);
    if (!MontageComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPMoveMontageComponent"), *GetNameSafe(Character));
        return EBTNodeResult::Failed;
    }

    // 몽타주 가져오기
    UAnimMontage* Montage = Cast<UAnimMontage>(BlackboardComp->GetValueAsObject(SelectOpeningMontageKey));
    // 몽타주 오브젝트 초기화 방지를 위해 블랙보드에 넣어놓는다. 
    if (!Montage)
    {
        Montage = ResolveMontage(Character);

        if (Montage)
        {
            BlackboardComp->SetValueAsObject(SelectOpeningMontageKey, Montage);
        }
    }

    if (!Montage)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] Can't Find MoveMontage.. (ActionName : %s)"), *GetNameSafe(Character), *ActionName.ToString());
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
    
    // 블랙보드 값에 TargetActor가 있다면 몽타주 섹션을 변경한다. 
    USkeletalMeshComponent* Mesh = Character->GetMesh();
    UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
    if (BlackboardComp->GetValueAsObject(TargetActorKey))
    {
        if (AnimInstance)
        {
            if (AnimInstance->Montage_GetCurrentSection(Montage) != OpeningSectionKey)
            {
                // 몽타주가 종료되면 bIsOpening을 false로 바꾼다. 
                 FOnMontageEnded OnEnded = FOnMontageEnded::CreateWeakLambda(
                    BlackboardComp,
                    [BlackboardComp](UAnimMontage* EndedMontage, bool bInterrupted)
                    {
                        BlackboardComp->SetValueAsBool(IsOpeningKey, false);
                    }
                );

                AnimInstance->Montage_SetEndDelegate(OnEnded, Montage);
                // 섹션 넘기기 
                MontageComp->JumpMoveMontageToSection(OpeningSectionKey);
                BlackboardComp->SetValueAsBool(IsOpeningStaredKey, true);

                const FName CurrentSection =
                    AnimInstance->Montage_GetCurrentSection(Montage);

                UE_LOG(LogROPCharacter, Warning,
                    TEXT("Opening: Montage=%s Section=%s EndExists=%d"),
                    *GetNameSafe(Montage),
                    *CurrentSection.ToString(),
                    Montage->GetSectionIndex(OpeningSectionKey) != INDEX_NONE);

                BlackboardComp->SetValueAsBool(
                    IsOpeningStaredKey,
                    CurrentSection == OpeningSectionKey);
            }
        }
    }

    return Result;
}

void UROPBTTask_PlayOpening::OnTaskFinished(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, EBTNodeResult::Type TaskResult)
{
    StopMoveMontage(OwnerComp);

    Super::OnTaskFinished(OwnerComp, NodeMemory, TaskResult);
}

UAnimMontage* UROPBTTask_PlayOpening::ResolveMontage(const ACharacter* Character) const
{
    if (!OpeningMontage.IsEmpty())
    {
        const int32 RandNum = FMath::RandHelper(OpeningMontage.Num());
        // 랜덤으로 지정한 몽타주 설정. 
        if (IsValid(OpeningMontage[RandNum]))
        {
            return OpeningMontage[RandNum];
        }
    }

    // Action Name으로 가져오기
    const UROPActionGroupComponent* ActionGroupComp = UROPGameplayFunctionLibrary::GetActionGroupComponent(Character);
    return (ActionGroupComp && !ActionName.IsNone()) ? ActionGroupComp->GetMontage(ActionName) : nullptr;
}

void UROPBTTask_PlayOpening::StopMoveMontage(UBehaviorTreeComponent& OwnerComp) const
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    ACharacter* Character = AIController ? Cast<ACharacter>(AIController->GetPawn()) : nullptr;
    UBlackboardComponent* BlackboardComp = OwnerComp.GetBlackboardComponent();
    if (!BlackboardComp)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] No ROPBlackBoardComponent"), *GetNameSafe(Character));
    }
    UAnimMontage* Montage = Cast<UAnimMontage>(BlackboardComp->GetValueAsObject(SelectOpeningMontageKey));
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
