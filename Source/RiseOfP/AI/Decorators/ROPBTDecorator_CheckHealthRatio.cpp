// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_CheckHealthRatio.h"
#include <BehaviorTree/BlackboardComponent.h>

#include <Character/ROPCharacterBase.h>

UROPBTDecorator_CheckHealthRatio::UROPBTDecorator_CheckHealthRatio(
    const FObjectInitializer& ObjectInitializer)
    : Super(ObjectInitializer)
{
    NodeName = TEXT("체력 비율 검사");

    BlackboardKey.AddObjectFilter(
        this,
        GET_MEMBER_NAME_CHECKED(
            UROPBTDecorator_CheckHealthRatio, BlackboardKey),
        AActor::StaticClass());

    BlackboardKey.SelectedKeyName = TEXT("SelfActor");
}

bool UROPBTDecorator_CheckHealthRatio::CalculateRawConditionValue(
    UBehaviorTreeComponent& OwnerComp,
    uint8* NodeMemory) const
{
    const UBlackboardComponent* BBComp =
        OwnerComp.GetBlackboardComponent();

    if (!BBComp)
    {
        return false;
    }

    const AROPCharacterBase* Character =
        Cast<AROPCharacterBase>(
            BBComp->GetValueAsObject(BlackboardKey.SelectedKeyName));

    if (!IsValid(Character))
    {
        return false;
    }

    const float MaxHealth = Character->GetMaxHealth();

    if (MaxHealth <= 0.f)
    {
        return false;
    }

    const float CurrentPercent =
        Character->GetHealth() / MaxHealth * 100.f;

    return CurrentPercent <= HealthPercent;
}