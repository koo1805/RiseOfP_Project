// Fill out your copyright notice in the Description page of Project Settings.


#include "AI/Decorators/ROPBTDecorator_CheckRandom.h"
#include <GlobalDefines/ROPLogDefines.h>

UROPBTDecorator_CheckRandom::UROPBTDecorator_CheckRandom(const FObjectInitializer& ObjectInitializer)
{
    NodeName = TEXT("랜덤 검사");
}

bool UROPBTDecorator_CheckRandom::CalculateRawConditionValue(UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory) const
{
    if (Percent < 0 || Percent > 100)
    {
        UE_LOG(LogROPCharacter, Warning, TEXT("[%s] 확률이 0이하 또는 100 이상임."), *GetName());
        return false;
    }
    
    return FMath::RandRange(1, 100) <= Percent;
}
