// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Tasks/ROPBTTask_ChangeMoveSpeedRate.h"

#include <AIController.h>
#include <BehaviorTree/BehaviorTreeComponent.h>
#include <Character/Components/ROPMoveMontageComponent.h>
#include <FunctionLibrary/ROPGameplayFunctionLibrary.h>
#include <GameFramework/Pawn.h>

UROPBTTask_ChangeMoveSpeedRate::UROPBTTask_ChangeMoveSpeedRate(const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("이동속도 배율 변경");
}

EBTNodeResult::Type UROPBTTask_ChangeMoveSpeedRate::ExecuteTask(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
    const AAIController* AIController = OwnerComp.GetAIOwner();
    const APawn* Monster = AIController ? AIController->GetPawn() : nullptr;
    if (!Monster || Rates.IsEmpty())
    {
        return EBTNodeResult::Failed;
    }

    UROPMoveMontageComponent* MoveMontageComp = UROPGameplayFunctionLibrary::GetMoveMontageComponent(Monster);
    if (!MoveMontageComp)
    {
        return EBTNodeResult::Failed;
    }

    const float SelectedRate = Rates[FMath::RandHelper(Rates.Num())];
    return MoveMontageComp->SetMoveSpeedRate(SelectedRate) ? EBTNodeResult::Succeeded : EBTNodeResult::Failed;
}

FString UROPBTTask_ChangeMoveSpeedRate::GetStaticDescription() const
{
    TArray<FString> RateStrings;
    for (const float Rate : Rates)
    {
        RateStrings.Add(FString::Printf(TEXT("%.2f"), Rate));
    }

    return FString::Printf(TEXT("%s\nRates: [ %s ]"), *Super::GetStaticDescription(), *FString::Join(RateStrings, TEXT(", ")));
}

